//! What RoozPod fetches from the internet, in the background: the entertainment
//! calendar (the same file as RoozPod 1). Weather, air quality and updates come later.
use crate::State;
use std::time::{Duration, SystemTime};
use tauri::{AppHandle, Emitter, Manager};

const FUN_URL: &str = "https://raw.githubusercontent.com/da3m0nz/RoozPod/data/entertainment.tsv";
const FUN_LIMIT: u64 = 4 << 20;

pub fn agent() -> ureq::Agent {
    ureq::AgentBuilder::new().try_proxy_from_env(true).timeout(Duration::from_secs(30)).user_agent(concat!("RoozPod/", env!("CARGO_PKG_VERSION"))).build()
}

fn fun_path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_cache_dir().ok().map(|d| d.join("entertainment.tsv")) }

/// The list saved last time, read at start; returns when it was saved.
pub fn load_fun_cache(app: &AppHandle) {
    let Some(p) = fun_path(app) else { return };
    let Ok(text) = std::fs::read_to_string(&p) else { return };
    let st = app.state::<State>();
    if st.engine.lock().unwrap().entertainment_load(&text).is_some() {
        let when = std::fs::metadata(&p).and_then(|m| m.modified()).ok();
        *st.fun.lock().unwrap() = FunState { time: when, ..Default::default() };
    }
}

#[derive(Default, Clone)]
pub struct FunState { pub time: Option<SystemTime>, pub busy: bool, pub failed: bool }

/// Fetches the list when a kind of it is on and it is older than 12 hours (an hour after a failure).
pub fn maybe_fetch_fun(app: &AppHandle, force: bool) {
    let st = app.state::<State>();
    if st.settings.lock().unwrap().mask & roozpod_core::FUN_ALL == 0 { return; }
    {
        let mut f = st.fun.lock().unwrap();
        let age = f.time.and_then(|t| t.elapsed().ok()).unwrap_or(Duration::MAX);
        if f.busy || (!force && age < Duration::from_secs(if f.failed { 3600 } else { 12 * 3600 })) { return; }
        f.busy = true;
    }
    let app = app.clone();
    std::thread::spawn(move || {
        let text = agent().get(FUN_URL).call().ok().and_then(|r| {
            let mut s = String::new();
            use std::io::Read;
            r.into_reader().take(FUN_LIMIT).read_to_string(&mut s).ok().map(|_| s)
        });
        let st = app.state::<State>();
        let ok = text.as_ref().is_some_and(|t| st.engine.lock().unwrap().entertainment_load(t).is_some());
        if ok {
            if let (Some(p), Some(t)) = (fun_path(&app), &text) {
                if let Some(d) = p.parent() { let _ = std::fs::create_dir_all(d); }
                let _ = std::fs::write(p, t);
            }
        }
        {
            let mut f = st.fun.lock().unwrap();
            f.busy = false;
            f.failed = !ok;
            if ok { f.time = Some(SystemTime::now()); }
        }
        let _ = app.emit("data", ());
    });
}
