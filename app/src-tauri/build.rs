// Copies the fonts and icons the interface uses from assets/ into ui/assets/
// (not kept in git), then runs Tauri's build step.
use std::{fs, path::Path};

fn copy(from: &Path, to: &Path) {
    println!("cargo:rerun-if-changed={}", from.display());
    if fs::read(to).ok() != fs::read(from).ok() { fs::copy(from, to).expect("copy asset"); }
}

fn main() {
    let assets = Path::new("../../assets");
    let out = Path::new("../ui/assets");
    for dir in ["fonts", "icons", "weather"] { fs::create_dir_all(out.join(dir)).unwrap(); }
    for f in ["Vazirmatn.ttf", "Doran-Bold.ttf", "Inter.ttf", "Against.otf"] { copy(&assets.join(f), &out.join("fonts").join(f)); }
    copy(&assets.join("icon.svg"), &out.join("app-icon.svg"));   // the first-run screen and the sidebar
    // new files in these folders run the copy again
    for dir in ["fluent", "meteocons"] { println!("cargo:rerun-if-changed={}", assets.join(dir).display()); }
    for e in fs::read_dir(assets.join("fluent")).unwrap().flatten() {
        let p = e.path();
        if p.extension().is_some_and(|x| x == "svg") { copy(&p, &out.join("icons").join(p.file_name().unwrap())); }
    }
    for e in fs::read_dir(assets.join("meteocons")).unwrap().flatten() {
        let p = e.path();
        if p.extension().is_some_and(|x| x == "svg") { copy(&p, &out.join("weather").join(p.file_name().unwrap())); }
    }
    println!("cargo:rerun-if-env-changed=WAQI_TOKEN");
    tauri_build::build()
}
