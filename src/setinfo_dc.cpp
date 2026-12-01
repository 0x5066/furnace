#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "setinfo_dc.h"

// Delay-compensated SetInfo buffer.
//
// winamp input plugins buffer ahead: GetWrittenTime() reflects how far we
// have fed the output module (depending on buffer length),
// while GetOutputTime() reflects what the user actually hears.
// Calling SetInfo() with live engine position makes the row/order display
// run ahead of playback by the size of that buffer.
//
// This module timestamps each SetInfo argument set at write-time and serves
// back the entry that best matches the current output clock at read-time,
// keeping the display in sync with what is audible.

// ---- tunables ---------------------------------------------------------------

// Circular buffer depth.  Each entry covers one rendered chunk (~13 ms at
// 576 samples / 44100 Hz).  256 entries spans ~3.3 s, comfortably exceeding
// any realistic output latency.
#define DC_SLOTS   256

// Entries whose timestamp differs from the output clock by more than this
// many milliseconds are treated as unusable.
#define DC_WINDOW  400

// ---- storage ----------------------------------------------------------------

static SIFrame          g_ring[DC_SLOTS];
static int              g_head    = 0;   // next slot to write
static int              g_fill    = 0;   // number of valid entries
static int              g_cursor  = 0;   // last slot returned by si_get
static CRITICAL_SECTION g_lock;

// ---- lifecycle --------------------------------------------------------------

void si_init()
{
  InitializeCriticalSection(&g_lock);
  EnterCriticalSection(&g_lock);
  g_head   = 0;
  g_fill   = 0;
  g_cursor = 0;
  LeaveCriticalSection(&g_lock);
}

void si_deinit()
{
  EnterCriticalSection(&g_lock);
  g_fill = 0;
  LeaveCriticalSection(&g_lock);
  DeleteCriticalSection(&g_lock);
}

// ---- write side -------------------------------------------------------------

void si_push(int kbps, int srate, int chans, int synced, int timestamp)
{
  EnterCriticalSection(&g_lock);

  SIFrame* slot   = &g_ring[g_head];
  slot->timestamp = timestamp;
  slot->kbps      = kbps;
  slot->srate     = srate;
  slot->chans     = chans;
  slot->synced    = synced;

  g_head = (g_head + 1) % DC_SLOTS;
  if (g_fill < DC_SLOTS) g_fill++;

  LeaveCriticalSection(&g_lock);
}

// ---- read side --------------------------------------------------------------

bool si_get(int now, SIFrame& out)
{
  EnterCriticalSection(&g_lock);

  if (g_fill == 0) {
    LeaveCriticalSection(&g_lock);
    return false;
  }

  if (g_fill == 1) {
    out = g_ring[0];
    LeaveCriticalSection(&g_lock);
    return true;
  }

  // Walk the ring from the last returned position.  The output clock only
  // moves forward, so the best match is always at or ahead of g_cursor —
  // no need to restart the search from the beginning each call.
  int best_delta = 0x7fffffff;
  int best_slot  = -1;
  int idx        = g_cursor;

  for (int n = 0; n < g_fill; n++) {
    if (idx >= DC_SLOTS) idx = 0;

    int delta = now - g_ring[idx].timestamp;
    if (delta < 0) delta = -delta;

    if (delta < best_delta) {
      best_delta = delta;
      best_slot  = idx;
    }

    // Precision within half a frame (~6 ms) — nothing closer exists.
    if (best_delta <= 6) break;

    idx++;
  }

  if (best_slot < 0 || best_delta > DC_WINDOW) {
    LeaveCriticalSection(&g_lock);
    return false;
  }

  out      = g_ring[best_slot];
  g_cursor = best_slot;
  LeaveCriticalSection(&g_lock);
  return true;
}
