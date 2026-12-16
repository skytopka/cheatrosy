#pragma once
#include <string>

// Overlay-side session liveness. Reads g_sng_user / g_sng_key populated by
// parse_sng_cred_from_cmdline() at startup.
// Spawns a worker thread that pings /v1/heartbeat every 30s. On a hard
// revoke the overlay unloads itself (best-effort SendInput to host window
// to request close, then ExitProcess).
namespace sng_session {

// Start the 30s loop. Idempotent — safe to call once from WinMain.
// Does nothing if no creds were handed in by the loader (dev-launch case).
void start();

} // namespace sng_session
