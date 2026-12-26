// SPDX-License-Identifier: GPL-2.0
/*
 * MT6985 GPUEB power handshake for mainline panthor.
 *
 * This is the minimal client needed by the Mali CSF driver: tell the GPUEB
 * firmware where the shared status/debug memory is, then ask it to release
 * the GPU for MCU boot.
 */

#include <linux/debugfs.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/printk.h>
#include <linux/seq_file.h>
#include <linux/soc/mediatek/mt6985_gpueb.h>
#include <linux/soc/mediatek/mtk_tinysys_ipi.h>

#include "gpueb_ipi.h"
#include "gpueb_reserved_mem.h"
#include "gpufreq_ipi.h"

static DEFINE_MUTEX(gpueb_power_lock);
static struct gpufreq_ipi_data gpueb_power_recv_msg;
static int gpueb_power_channel = -1;
static bool gpueb_power_registered;

static int gpueb_gpufreq_status_show(struct seq_file *s, void *unused)
{
	phys_addr_t va = gpueb_get_reserve_mem_virt_by_name("MEM_ID_GPUFREQ");
	u32 *p = (u32 *)(uintptr_t)va;
	unsigned int i;

	if (!va || IS_ERR_VALUE(va)) {
		seq_puts(s, "MEM_ID_GPUFREQ not available\n");
		return 0;
	}

	for (i = 0; i < 64; i++)
		seq_printf(s, "%08x%c", p[i], (i % 8 == 7) ? '\n' : ' ');

	return 0;
}
DEFINE_SHOW_ATTRIBUTE(gpueb_gpufreq_status);

static int gpueb_power_init_locked(void)
{
	struct gpufreq_ipi_data msg = {};
	phys_addr_t shared_mem_pa;
	phys_addr_t shared_mem_size;
	int ret;

	if (gpueb_power_registered)
		return 0;

	if (!gpueb_ipidev.ipi_inited)
		return -EPROBE_DEFER;

	gpueb_power_channel = gpueb_get_send_PIN_ID_by_name("IPI_ID_GPUFREQ");
	if (gpueb_power_channel < 0)
		return -ENODEV;

	ret = mtk_ipi_register(&gpueb_ipidev, gpueb_power_channel, NULL, NULL,
			       &gpueb_power_recv_msg);
	if (ret != IPI_ACTION_DONE && ret != IPI_DUPLEX) {
		pr_err("MT6985-GPUEB: mtk_ipi_register(ch=%d) failed: %d\n",
		       gpueb_power_channel, ret);
		return -EIO;
	}

	shared_mem_pa = gpueb_get_reserve_mem_phys_by_name("MEM_ID_GPUFREQ");
	shared_mem_size = gpueb_get_reserve_mem_size_by_name("MEM_ID_GPUFREQ");
	if (!shared_mem_pa || !shared_mem_size)
		return -ENOMEM;

	msg.cmd_id = CMD_INIT_SHARED_MEM;
	msg.u.shared_mem.base = shared_mem_pa;
	msg.u.shared_mem.size = shared_mem_size;

	ret = mtk_ipi_send_compl(&gpueb_ipidev, gpueb_power_channel,
				 IPI_SEND_POLLING, &msg,
				 GPUFREQ_IPI_DATA_LEN, IPI_TIMEOUT_MS);
	if (ret != IPI_ACTION_DONE) {
		pr_err("MT6985-GPUEB: CMD_INIT_SHARED_MEM failed: %d\n", ret);
		return -EIO;
	}

	gpueb_power_registered = true;
	debugfs_create_file("gpueb_gpufreq_status", 0444, NULL, NULL,
			    &gpueb_gpufreq_status_fops);
	pr_info("MT6985-GPUEB: CMD_INIT_SHARED_MEM done (pa=%pa sz=%pa ack=%d)\n",
		&shared_mem_pa, &shared_mem_size,
		gpueb_power_recv_msg.u.return_value);
	return 0;
}

static int gpueb_power_commit_locked(int target, int oppidx)
{
	struct gpufreq_ipi_data msg = {};
	static unsigned int commit_count;
	int ret;

	msg.cmd_id = CMD_COMMIT;
	msg.target = target;
	msg.u.oppidx = oppidx;

	ret = mtk_ipi_send_compl(&gpueb_ipidev, gpueb_power_channel,
				 IPI_SEND_POLLING, &msg,
				 GPUFREQ_IPI_DATA_LEN, IPI_TIMEOUT_MS);
	if (ret != IPI_ACTION_DONE)
		return -EIO;

	if (commit_count++ < 64)
		pr_info("MT6985-GPUEB: COMMIT target=%u idx=%d transport=%d ack=%d\n",
			target, oppidx, ret, gpueb_power_recv_msg.u.return_value);

	if (gpueb_power_recv_msg.u.return_value < 0)
		return gpueb_power_recv_msg.u.return_value;

	return 0;
}

bool mt6985_gpueb_available(void)
{
	struct device_node *np;
	bool available;

	np = of_find_compatible_node(NULL, NULL, "mediatek,gpueb");
	available = np != NULL;
	of_node_put(np);

	return available;
}
EXPORT_SYMBOL_GPL(mt6985_gpueb_available);

int mt6985_gpueb_power_control(unsigned int power_on)
{
	struct gpufreq_ipi_data msg = {};
	int ret;

	mutex_lock(&gpueb_power_lock);

	ret = gpueb_power_init_locked();
	if (ret)
		goto out;

	msg.cmd_id = CMD_POWER_CONTROL;
	msg.u.power_state = power_on ? POWER_ON : POWER_OFF;

	ret = mtk_ipi_send_compl(&gpueb_ipidev, gpueb_power_channel,
				 IPI_SEND_POLLING, &msg,
				 GPUFREQ_IPI_DATA_LEN, IPI_TIMEOUT_MS);
	if (ret != IPI_ACTION_DONE) {
		pr_err("MT6985-GPUEB: CMD_POWER_CONTROL(%u) failed: %d\n",
		       power_on, ret);
		ret = -EIO;
		goto out;
	}

	if (gpueb_power_recv_msg.u.return_value < 0)
		ret = gpueb_power_recv_msg.u.return_value;
	else
		ret = 0;

	pr_info("MT6985-GPUEB: power_control(%u) ret=%d\n", power_on, ret);

out:
	mutex_unlock(&gpueb_power_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(mt6985_gpueb_power_control);

int mt6985_gpueb_power_on(void)
{
	return mt6985_gpueb_power_control(true);
}
EXPORT_SYMBOL_GPL(mt6985_gpueb_power_on);

int mt6985_gpueb_commit(unsigned int target, unsigned int oppidx)
{
	int ret;

	mutex_lock(&gpueb_power_lock);

	ret = gpueb_power_init_locked();
	if (!ret)
		ret = gpueb_power_commit_locked(target, oppidx);

	mutex_unlock(&gpueb_power_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(mt6985_gpueb_commit);
