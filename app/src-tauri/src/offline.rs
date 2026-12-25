//! «دادهٔ آفلاین»: what is kept on this computer for days without internet (the forecast and the
//! usual weather, «امروز در تاریخ» for three months, the personal calendars and wallpapers
//! downloaded ahead), and renewing it all at once.
use serde::Serialize;
use tauri::AppHandle;

#[derive(Serialize)]
pub struct OfflineInfo {
    /// days of forecast from today, and of usual weather after them
    forecast: i32,
    normal: i32,
    /// minutes since the forecast came; None before the first one
    updated: Option<u64>,
    /// days of «امروز در تاریخ» ready from today
    history: i32,
    /// wallpapers downloaded ahead
    pictures: usize,
    /// all of it on disk, in bytes
    bytes: u64,
}

#[tauri::command]
pub fn offline_info(app: AppHandle) -> OfflineInfo {
    let (forecast, normal, updated) = crate::weather::kept(&app);
    let (hb, history) = crate::extras::history_kept(&app);
    let (pictures, wb) = crate::wallpaper::ahead_kept(&app);
    OfflineInfo { forecast, normal, updated, history, pictures, bytes: crate::weather::cache_size(&app) + hb + wb + crate::feeds::kept_size(&app) }
}

/// «به‌روزرسانی الان»: everything is fetched again in the background.
#[tauri::command]
pub fn offline_refresh(app: AppHandle) {
    crate::weather::force(&app);
    crate::extras::read_ahead(&app);
    crate::feeds::maybe_fetch(&app, true);
    crate::wallpaper::fill_now(&app);
}
