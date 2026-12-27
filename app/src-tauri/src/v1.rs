//! What RoozPod 1 saved, read once on the first start of RoozPod 2: the registry
//! (HKCU\Software\RoozPod) on Windows, the app's defaults on macOS.
#![allow(dead_code)]

/// RoozPod 1's saved values, by their Windows (registry) names.
pub struct Old {
    #[cfg(windows)]
    key: winreg::RegKey,
    #[cfg(target_os = "macos")]
    dict: plist::Dictionary,
}

impl Old {
    #[cfg(windows)]
    pub fn open() -> Option<Old> {
        use winreg::{enums::HKEY_CURRENT_USER, RegKey};
        RegKey::predef(HKEY_CURRENT_USER).open_subkey(r"Software\RoozPod").ok().map(|key| Old { key })
    }
    #[cfg(target_os = "macos")]
    pub fn open() -> Option<Old> {
        // `defaults export` reads through the preferences cache, unlike the file itself.
        let out = std::process::Command::new("/usr/bin/defaults").args(["export", "io.github.da3m0nz.RoozPod", "-"]).output().ok()?;
        let value = plist::Value::from_reader_xml(&out.stdout[..]).ok()?;
        let dict = value.into_dictionary()?;
        (!dict.is_empty()).then_some(Old { dict })
    }
    #[cfg(not(any(windows, target_os = "macos")))]
    pub fn open() -> Option<Old> { None }

    #[cfg(target_os = "macos")]
    fn mac_name(name: &str) -> &str {
        match name {
            "Reminders" => "localReminders", "Notes" => "notes", "NoteDays" => "noteDays", "ReminderNotes" => "reminderNotes",
            "Display4" => "display4", "Theme" => "theme", "PrayerCity" => "prayerTimesCity", "SyncPath" => "syncFolder", "Sync" => "sync",
            o => o,
        }
    }

    pub fn bytes(&self, name: &str) -> Vec<u8> {
        #[cfg(windows)]
        return self.key.get_raw_value(name).map(|v| v.bytes).unwrap_or_default();
        #[cfg(target_os = "macos")]
        return self.dict.get(Self::mac_name(name)).and_then(|v| v.as_data()).map(|d| d.to_vec()).unwrap_or_default();
        #[allow(unreachable_code)]
        { let _ = name; Vec::new() }
    }

    /// A number: a DWORD on Windows; on macOS an integer or a boolean under its own name.
    pub fn int(&self, name: &str) -> Option<i64> {
        #[cfg(windows)]
        return self.key.get_value::<u32, _>(name).ok().map(|v| v as i64);
        #[cfg(target_os = "macos")]
        return self.dict.get(Self::mac_name(name)).and_then(|v| v.as_signed_integer().or_else(|| v.as_boolean().map(|b| b as i64)));
        #[allow(unreachable_code)]
        { let _ = name; None }
    }

    pub fn string(&self, name: &str) -> Option<String> {
        #[cfg(windows)]
        return self.key.get_value::<String, _>(name).ok();
        #[cfg(target_os = "macos")]
        return self.dict.get(Self::mac_name(name)).and_then(|v| v.as_string()).map(str::to_string);
        #[allow(unreachable_code)]
        { let _ = name; None }
    }

    pub fn data(&self) -> crate::data::Data {
        crate::data::from_v1(&self.bytes("Reminders"), &self.bytes("Notes"), &self.bytes("NoteDays"), &self.bytes("ReminderNotes"))
    }

    /// The settings RoozPod 2 has so far.
    pub fn settings(&self, s: &mut crate::settings::Settings) {
        // «جولای، آگوست» is the default from 2.0.1, also for settings brought over from 1.x
        if let Some(m) = self.int("Display4") { s.mask = (m as u32 | roozpod_core::ENGLISH_MONTH) & roozpod_core::PREF_MASK; }
        #[cfg(windows)]
        if let Some(v) = self.int("Planner") {
            s.appearance = ((v & 255) % 3) as u8;
            s.hotkeys = (v >> 28) & 1 == 0;
            s.city = ((v >> 9) & 255) as usize;
            s.method = ((v >> 17) & 7) as usize;
            s.hanafi = (v >> 20) & 1 == 1;
            s.prayers = (v >> 21) & 1 == 0;
            s.close_outside = (v >> 31) & 1 == 1;
            s.adhan = (v >> 22) & 1 == 1;
            s.meeting_alert = (v >> 8) & 1 == 1;
            s.update_check = (v >> 23) & 1 == 0;
            s.onboarded = (v >> 29) & 1 == 1;
            s.opacity = [((v >> 24) & 3) as u8, ((v >> 26) & 3) as u8, 0];
        }
        #[cfg(windows)]
        {
            if let Some(v) = self.int("City") { s.city = v.max(0) as usize; }
            if let Some(v) = self.int("Widget") {
                s.weather = (v >> 1) & 1 == 0;
                s.weather_alert = (v >> 2) & 1 == 0;
                s.widgets = [v & 1 == 1, (v >> 3) & 1 == 1, (v >> 4) & 1 == 1];
            }
            for k in 0..3 {
                let (x, y) = if k == 0 { ("WidgetX".to_string(), "WidgetY".to_string()) } else { (format!("WidgetX{k}"), format!("WidgetY{k}")) };
                if let (Some(x), Some(y)) = (self.int(&x), self.int(&y)) { if (x, y) != (0, 0) { s.widget_places[k] = Some((x as u32 as i32, y as u32 as i32)); } }
            }
            if let Some(v) = self.int("PrayerCity") { s.prayer_city = v.max(0) as usize; }
            if let Some(v) = self.int("Clocks") { s.clocks = [(v & 511) as usize, ((v >> 9) & 511) as usize]; s.show_clocks = (v >> 18) & 1 == 0; }
        }
        if let Some(v) = self.int("Sync") { s.sync = v & 1 == 1; }
        if let Some(p) = self.string("SyncPath") { s.sync_path = p; }
        // RoozPod 1's themes, in the same order up to 6 (aurora glass became «فیروزه», the starry
        // night «شب», the meadow «باغ», retro «غروب»); its eighth theme is gone, so it becomes «غروب».
        if let Some(v) = self.int("Theme").or_else(|| self.int("theme")) { s.theme = match v { 0..=6 => v as u8, 7 => 6, _ => 0 }; }
        #[cfg(windows)]
        if let Some(v) = self.int("FullSize") { if v > 0 { s.full_size = (((v >> 16) & 0xffff) as f64, (v & 0xffff) as f64); } }
        #[cfg(target_os = "macos")]
        {
            if let Some(v) = self.int("appearance") { s.appearance = (v.max(0) % 3) as u8; }
            if let Some(v) = self.int("noHotkey") { s.hotkeys = v == 0; }
            if let Some(v) = self.int("prayerCity") { s.city = v.max(0) as usize; }
            if let Some(v) = self.int("prayerMethod") { s.method = v.max(0) as usize; }
            if let Some(v) = self.int("prayerAsr") { s.hanafi = v & 1 == 1; }
            if let Some(v) = self.int("prayerTimesCity") { s.prayer_city = v.max(0) as usize; }
            if let Some(v) = self.int("clock2") { s.clocks[0] = v.max(0) as usize; }
            if let Some(v) = self.int("clock3") { s.clocks[1] = v.max(0) as usize; }
            if let Some(v) = self.int("prayerHidden") { s.prayers = v == 0; }
            if let Some(v) = self.int("noWeather") { s.weather = v == 0; }
            if let Some(v) = self.int("noWeatherAlert") { s.weather_alert = v == 0; }
            if let Some(v) = self.int("hideClocks") { s.show_clocks = v == 0; }
            if let Some(v) = self.int("closeOutside") { s.close_outside = v != 0; }
            if let Some(v) = self.int("meetingAlert") { s.meeting_alert = v != 0; }
            if let Some(v) = self.int("prayerNotice") { s.adhan = v != 0; }
            if let Some(v) = self.int("noUpdateCheck") { s.update_check = v == 0; }
            if let Some(v) = self.int("menuBarExtra") { s.bar_extra = (v.max(0) % 3) as u8; }
            if let Some(v) = self.int("onboarded") { s.onboarded = v != 0; }
            if let Some(v) = self.int("boardOpacity") { s.opacity[0] = (v & 3) as u8; }
            if let Some(v) = self.int("hoverOpacity") { s.opacity[1] = (v & 3) as u8; }
            // the widgets (their places are measured from the bottom of the screen there, so they start afresh)
            if let Some(v) = self.int("desktopWidgets") { s.widgets = [v & 1 == 1, (v >> 1) & 1 == 1, (v >> 2) & 1 == 1]; }
            else if let Some(v) = self.int("desktopCalendar") { s.widgets[0] = v != 0; }
        }
    }
}
