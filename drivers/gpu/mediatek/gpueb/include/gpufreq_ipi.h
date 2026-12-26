/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal GPUFREQ <-> GPUEB IPI definitions for MT6985 panthor bring-up.
 * Layout must stay aligned with the MT6985 GPUEB firmware's gpufreq_ipi.h
 * (6 x 32-bit words = 24 bytes per IPI slot).
 */
#ifndef __GPUFREQ_IPI_H__
#define __GPUFREQ_IPI_H__

#include <linux/types.h>

#define GPUFREQ_IPI_DATA_LEN \
	(sizeof(struct gpufreq_ipi_data) / sizeof(unsigned int))

enum gpufreq_ipi_cmd {
	CMD_INIT_SHARED_MEM = 0,
	CMD_GET_FREQ_BY_IDX = 1,
	CMD_GET_POWER_BY_IDX = 2,
	CMD_GET_OPPIDX_BY_FREQ = 3,
	CMD_GET_LEAKAGE_POWER = 4,
	CMD_SET_LIMIT = 5,
	CMD_POWER_CONTROL = 6,
	CMD_ACTIVE_SLEEP_CONTROL = 7,
	CMD_COMMIT = 8,
	CMD_DUAL_COMMIT = 9,
	CMD_PDCA_CONFIG = 10,
	CMD_UPDATE_DEBUG_OPP_INFO = 11,
	CMD_SWITCH_LIMIT = 12,
	CMD_FIX_TARGET_OPPIDX = 13,
	CMD_FIX_DUAL_TARGET_OPPIDX = 14,
	CMD_FIX_CUSTOM_FREQ_VOLT = 15,
	CMD_FIX_DUAL_CUSTOM_FREQ_VOLT = 16,
	CMD_SET_MFGSYS_CONFIG = 17,
	CMD_MSSV_COMMIT = 18,
	CMD_NUM = 19,
};

enum gpufreq_target {
	TARGET_DEFAULT = 0,
	TARGET_GPU = 1,
	TARGET_STACK = 2,
	TARGET_INVALID,
};

enum gpufreq_power_state {
	POWER_OFF = 0,
	POWER_ON = 1,
};

struct gpufreq_ipi_data {
	enum gpufreq_ipi_cmd cmd_id;
	unsigned int target;
	union {
		int oppidx;
		int return_value;
		unsigned int freq;
		unsigned int volt;
		unsigned int power;
		unsigned int power_state;
		unsigned int mode;
		unsigned int value;
		struct {
			unsigned long long base;
			unsigned int size;
		} shared_mem;
		struct {
			unsigned int freq;
			unsigned int volt;
		} custom;
		struct {
			unsigned int limiter;
			int ceiling_info;
			int floor_info;
		} set_limit;
		struct {
			unsigned int target;
			unsigned int val;
		} mfg_cfg;
		struct {
			unsigned int target;
			unsigned int val;
		} mssv;
		struct {
			int gpu_oppidx;
			int stack_oppidx;
		} dual_commit;
		struct {
			unsigned int fgpu;
			unsigned int vgpu;
			unsigned int fstack;
			unsigned int vstack;
		} dual_custom;
	} u;
};

#endif /* __GPUFREQ_IPI_H__ */
