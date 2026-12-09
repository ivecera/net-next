/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _ZL3073X_CHAN_H
#define _ZL3073X_CHAN_H

#include <linux/bitfield.h>
#include <linux/stddef.h>
#include <linux/time64.h>
#include <linux/types.h>

#include "regs.h"

struct ptp_system_timestamp;
struct zl3073x_dev;

/**
 * struct zl3073x_chan - DPLL channel state
 * @ctrl: DPLL control register value
 * @mode_refsel: mode and reference selection register value
 * @ref_prio: reference priority registers (4 bits per ref, P/N packed)
 * @mon_status: monitor status register value
 * @refsel_status: reference selection status register value
 * @df_offset: frequency offset vs tracked reference in 2^-48 steps
 * @step_time_thresh: DPLL phase step in ns from which the device steps the
 *                    ToD at once (step-time) instead of pulling it in
 */
struct zl3073x_chan {
	struct_group(cfg,
		u8	ctrl;
		u8	mode_refsel;
		u8	ref_prio[ZL3073X_NUM_REFS / 2];
	);
	struct_group(stat,
		u8	mon_status;
		u8	refsel_status;
		s64	df_offset;
	);
	u32	step_time_thresh;
};

int zl3073x_chan_state_fetch(struct zl3073x_dev *zldev, u8 index);
const struct zl3073x_chan *zl3073x_chan_state_get(struct zl3073x_dev *zldev,
						 u8 index);
int zl3073x_chan_state_set(struct zl3073x_dev *zldev, u8 index,
			   const struct zl3073x_chan *chan);

int zl3073x_chan_state_update(struct zl3073x_dev *zldev, u8 index);
int zl3073x_chan_nco_mode_set(struct zl3073x_dev *zldev, u8 index);

int zl3073x_chan_tod_ready_wait(struct zl3073x_dev *zldev, u8 ch);
int zl3073x_chan_tod_read(struct zl3073x_dev *zldev, u8 ch,
			  bool next_hz, struct timespec64 *ts,
			  struct ptp_system_timestamp *sts);
int zl3073x_chan_tod_write(struct zl3073x_dev *zldev, u8 ch,
			   struct timespec64 ts);
int zl3073x_chan_tod_adjust(struct zl3073x_dev *zldev, u8 ch,
			    struct timespec64 delta);
int zl3073x_chan_tod_offset(struct zl3073x_dev *zldev, u8 ch, s64 *offset);
int zl3073x_chan_tod_step_wait(struct zl3073x_dev *zldev, u8 ch, s64 offset,
			       s64 delta_ns, s64 *sec_err);
int zl3073x_chan_phase_step_ready_wait(struct zl3073x_dev *zldev);
int zl3073x_chan_phase_step(struct zl3073x_dev *zldev, u8 ch,
			    u16 out_mask, s32 step_cycles, bool tod_step);

int zl3073x_chan_df_offset_set(struct zl3073x_dev *zldev, u8 ch, s64 offset);

/* The device steps the ToD counter together with the DPLL phase on a TIE
 * write, but derives the change of the ToD seconds from the change of the
 * nanoseconds alone: it adds a second when the nanoseconds drop by more
 * than about half a second (1..10 ms above it on the tested boards) and
 * never subtracts one. The ToD therefore ends up right only when the step
 * does not take the nanoseconds below zero, does not take them across
 * the next second unless it is below ZL_TIE_WR_WRAP_NS, and is not below
 * -ZL_TIE_WR_WRAP_NS; the margin in ZL_TIE_WR_WRAP_NS keeps the drops
 * the device has to judge clear of its threshold. zl3073x_chan_tie_write()
 * issues a write only when the ToD nanoseconds are in a window where this
 * holds, keeping ZL_TIE_WR_TOD_GUARD_NS before the window closes for the
 * command and its application by the device. A step outside
 * [ZL_TIE_WR_MIN_NS, ZL_TIE_WR_MAX_NS) has no such window and must be
 * split by the caller: one second through the ToD read-modify-write, the
 * rest through the TIE write.
 */
#define ZL_TIE_WR_TOD_GUARD_NS	(50 * NSEC_PER_MSEC)
#define ZL_TIE_WR_WRAP_NS	(NSEC_PER_SEC / 2 - 50 * NSEC_PER_MSEC)
#define ZL_TIE_WR_MIN_NS	(-ZL_TIE_WR_WRAP_NS)
#define ZL_TIE_WR_MAX_NS	(NSEC_PER_SEC - 2 * ZL_TIE_WR_TOD_GUARD_NS)

/**
 * zl3073x_chan_tie_needs_window - check if a TIE write needs a ToD window
 * @delta_ns: the step in nanoseconds
 *
 * Return: true if zl3073x_chan_tie_write() checks the ToD for @delta_ns
 */
static inline bool zl3073x_chan_tie_needs_window(s64 delta_ns)
{
	return delta_ns < 0 || delta_ns >= ZL_TIE_WR_WRAP_NS;
}

int zl3073x_chan_tie_ready_wait(struct zl3073x_dev *zldev);
int zl3073x_chan_tie_prepare(struct zl3073x_dev *zldev, u8 ch, s64 delta_ns);
int zl3073x_chan_tie_write(struct zl3073x_dev *zldev, u8 ch, s64 delta_ns,
			   s64 *offset);

/* Steps of ZL_TOD_STEP_MIN_NS or more are waited for with
 * zl3073x_chan_tod_step_wait(); a smaller one does not stand out from the
 * timing of the ToD reads, and a read that misses it is off by less than
 * that.
 */
#define ZL_TOD_STEP_MIN_NS	(2 * NSEC_PER_MSEC)

/**
 * zl3073x_chan_df_offset_get - get cached df_offset vs tracked reference
 * @chan: pointer to channel state
 *
 * Return: frequency offset in 2^-48 steps
 */
static inline s64
zl3073x_chan_df_offset_get(const struct zl3073x_chan *chan)
{
	return chan->df_offset;
}

/**
 * zl3073x_chan_step_time_thresh_get - get the step-time threshold
 * @chan: pointer to channel state
 *
 * Return: DPLL phase step in ns from which the device steps the ToD at once
 */
static inline u32
zl3073x_chan_step_time_thresh_get(const struct zl3073x_chan *chan)
{
	return chan->step_time_thresh;
}

/**
 * zl3073x_chan_mode_get - get DPLL channel operating mode
 * @chan: pointer to channel state
 *
 * Return: reference selection mode of the given DPLL channel
 */
static inline u8 zl3073x_chan_mode_get(const struct zl3073x_chan *chan)
{
	return FIELD_GET(ZL_DPLL_MODE_REFSEL_MODE, chan->mode_refsel);
}

/**
 * zl3073x_chan_ref_get - get manually selected reference
 * @chan: pointer to channel state
 *
 * Return: reference selected in forced reference lock mode
 */
static inline u8 zl3073x_chan_ref_get(const struct zl3073x_chan *chan)
{
	return FIELD_GET(ZL_DPLL_MODE_REFSEL_REF, chan->mode_refsel);
}

/**
 * zl3073x_chan_mode_set - set DPLL channel operating mode
 * @chan: pointer to channel state
 * @mode: mode to set
 */
static inline void zl3073x_chan_mode_set(struct zl3073x_chan *chan, u8 mode)
{
	FIELD_MODIFY(ZL_DPLL_MODE_REFSEL_MODE, &chan->mode_refsel, mode);
}

/**
 * zl3073x_chan_ref_set - set manually selected reference
 * @chan: pointer to channel state
 * @ref: reference to set
 */
static inline void zl3073x_chan_ref_set(struct zl3073x_chan *chan, u8 ref)
{
	FIELD_MODIFY(ZL_DPLL_MODE_REFSEL_REF, &chan->mode_refsel, ref);
}

/**
 * zl3073x_chan_ref_prio_get - get reference priority
 * @chan: pointer to channel state
 * @ref: input reference index
 *
 * Return: priority of the given reference <0, 15>
 */
static inline u8
zl3073x_chan_ref_prio_get(const struct zl3073x_chan *chan, u8 ref)
{
	u8 val = chan->ref_prio[ref / 2];

	if (!(ref & 1))
		return FIELD_GET(ZL_DPLL_REF_PRIO_REF_P, val);
	else
		return FIELD_GET(ZL_DPLL_REF_PRIO_REF_N, val);
}

/**
 * zl3073x_chan_ref_prio_set - set reference priority
 * @chan: pointer to channel state
 * @ref: input reference index
 * @prio: priority to set
 */
static inline void
zl3073x_chan_ref_prio_set(struct zl3073x_chan *chan, u8 ref, u8 prio)
{
	u8 *val = &chan->ref_prio[ref / 2];

	if (!(ref & 1))
		FIELD_MODIFY(ZL_DPLL_REF_PRIO_REF_P, val, prio);
	else
		FIELD_MODIFY(ZL_DPLL_REF_PRIO_REF_N, val, prio);
}

/**
 * zl3073x_chan_ref_is_selectable - check if reference is selectable
 * @chan: pointer to channel state
 * @ref: input reference index
 *
 * Return: true if the reference priority is not NONE, false otherwise
 */
static inline bool
zl3073x_chan_ref_is_selectable(const struct zl3073x_chan *chan, u8 ref)
{
	return zl3073x_chan_ref_prio_get(chan, ref) != ZL_DPLL_REF_PRIO_NONE;
}

/**
 * zl3073x_chan_lock_state_get - get DPLL channel lock state
 * @chan: pointer to channel state
 *
 * Return: lock state of the given DPLL channel
 */
static inline u8 zl3073x_chan_lock_state_get(const struct zl3073x_chan *chan)
{
	return FIELD_GET(ZL_DPLL_MON_STATUS_STATE, chan->mon_status);
}

/**
 * zl3073x_chan_is_locked - check if channel is locked to a reference
 * @chan: pointer to channel state
 *
 * Return: true if channel is locked, false otherwise
 */
static inline bool zl3073x_chan_is_locked(const struct zl3073x_chan *chan)
{
	u8 lock_state = zl3073x_chan_lock_state_get(chan);
	return lock_state == ZL_DPLL_MON_STATUS_STATE_LOCK;
}

/**
 * zl3073x_chan_mode_is_auto - check if channel is in automatic mode
 * @chan: pointer to channel state
 *
 * Return: true if channel is in automatic mode, false otherwise
 */
static inline bool zl3073x_chan_mode_is_auto(const struct zl3073x_chan *chan)
{
	return zl3073x_chan_mode_get(chan) == ZL_DPLL_MODE_REFSEL_MODE_AUTO;
}

/**
 * zl3073x_chan_mode_is_nco - check if channel is in NCO mode
 * @chan: pointer to channel state
 *
 * Return: true if channel is in NCO mode, false otherwise
 */
static inline bool zl3073x_chan_mode_is_nco(const struct zl3073x_chan *chan)
{
	return zl3073x_chan_mode_get(chan) == ZL_DPLL_MODE_REFSEL_MODE_NCO;
}

/**
 * zl3073x_chan_mode_is_reflock - check if channel is in reflock mode
 * @chan: pointer to channel state
 *
 * Return: true if channel is in reflock mode, false otherwise
 */
static inline bool zl3073x_chan_mode_is_reflock(const struct zl3073x_chan *chan)
{
	return zl3073x_chan_mode_get(chan) == ZL_DPLL_MODE_REFSEL_MODE_REFLOCK;
}

/**
 * zl3073x_chan_mode_supports_tie - check if channel mode supports TIE write
 * @chan: pointer to channel state
 *
 * TIE write is supported in AUTO and REFLOCK modes regardless of lock state.
 *
 * Return: true if TIE write is supported, false otherwise
 */
static inline bool
zl3073x_chan_mode_supports_tie(const struct zl3073x_chan *chan)
{
	return zl3073x_chan_mode_is_auto(chan) ||
		zl3073x_chan_mode_is_reflock(chan);
}

/**
 * zl3073x_chan_is_ho_ready - check if holdover is ready
 * @chan: pointer to channel state
 *
 * Return: true if holdover is ready, false otherwise
 */
static inline bool zl3073x_chan_is_ho_ready(const struct zl3073x_chan *chan)
{
	return !!FIELD_GET(ZL_DPLL_MON_STATUS_HO_READY, chan->mon_status);
}

/**
 * zl3073x_chan_refsel_state_get - get reference selection state
 * @chan: pointer to channel state
 *
 * Return: reference selection state of the given DPLL channel
 */
static inline u8 zl3073x_chan_refsel_state_get(const struct zl3073x_chan *chan)
{
	return FIELD_GET(ZL_DPLL_REFSEL_STATUS_STATE, chan->refsel_status);
}

/**
 * zl3073x_chan_refsel_ref_get - get currently selected reference in auto mode
 * @chan: pointer to channel state
 *
 * Return: reference selected by the DPLL in automatic mode
 */
static inline u8 zl3073x_chan_refsel_ref_get(const struct zl3073x_chan *chan)
{
	return FIELD_GET(ZL_DPLL_REFSEL_STATUS_REFSEL, chan->refsel_status);
}

#endif /* _ZL3073X_CHAN_H */
