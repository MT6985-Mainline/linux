/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __MT6985_GPUEB_H
#define __MT6985_GPUEB_H

#include <linux/types.h>

int mt6985_gpueb_power_control(unsigned int power_on);
int mt6985_gpueb_power_on(void);
bool mt6985_gpueb_available(void);

/*
 * Commit a working-table OPP index to the GPUEB (CMD_COMMIT).
 * Target values match enum gpufreq_target in
 * drivers/gpu/mediatek/gpueb/include/gpufreq_ipi.h: 1 = TARGET_GPU,
 * 2 = TARGET_STACK.
 */
int mt6985_gpueb_commit(unsigned int target, unsigned int oppidx);

#endif
