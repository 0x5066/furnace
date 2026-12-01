#pragma once

// ---------------------------------------------------------------------------
// SetInfo Delay Compensation — public interface
// ---------------------------------------------------------------------------
// See setinfo_dc.cpp for full documentation.
//
// Call order:
//   si_init()   — before starting the play thread
//   si_push()   — once per rendered chunk (at GetWrittenTime())
//   si_get()    — once per loop iteration  (at GetOutputTime())
//   si_deinit() — after the play thread exits
// ---------------------------------------------------------------------------

struct SIFrame {
  int timestamp;  // GetWrittenTime() value when this frame was pushed
  int kbps;       // kbps  field (chans or row,        per g_channelCountAsKbps)
  int srate;       // srate field (SAMPLERATE/1000 or order)
  int chans;       // chans field (FURNACE_CHANNELS() or 0)
  int synced;       // synced flag (!skipped)
};

extern void si_init();
extern void si_deinit();
extern void si_push(int kbps, int srate, int chans, int synced, int timestamp);
extern bool si_get(int now, SIFrame& out);
