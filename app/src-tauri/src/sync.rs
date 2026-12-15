//! Reminders and notes shared through a cloud folder (iCloud Drive, OneDrive, Dropbox):
//! RoozPod-sync.txt in RoozPod 1's format, so 1.x and 2 computers can share it.
use tauri::AppHandle;

/// Writes the sync file after a change, if sync is on.
pub fn write(_app: &AppHandle) {}
