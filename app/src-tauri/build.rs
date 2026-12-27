// Copies the fonts and icons the interface uses from assets/ into ui/assets/
// (not kept in git), then runs Tauri's build step.
use std::{fs, path::Path};

fn copy(from: &Path, to: &Path) {
    println!("cargo:rerun-if-changed={}", from.display());
    if fs::read(to).ok() != fs::read(from).ok() { fs::copy(from, to).expect("copy asset"); }
}

/// A weather icon with its SMIL animation tags taken out: the still copy for the light mode
/// («حالت سبک»), whose CSS can't stop an animation inside an <img>.
fn still(svg: &str) -> String {
    let mut out = String::with_capacity(svg.len());
    let mut rest = svg;
    while let Some(i) = rest.find("<animate") {
        out.push_str(&rest[..i]);
        let tag = &rest[i..];
        let close = tag.find('>').map_or(tag.len(), |e| e + 1);
        rest = if tag[..close].ends_with("/>") { &tag[close..] }
            else { tag.find("</animate").and_then(|e| tag[e..].find('>').map(|f| &tag[e + f + 1..])).unwrap_or("") };
    }
    out.push_str(rest);
    out
}

fn main() {
    let assets = Path::new("../../assets");
    let out = Path::new("../ui/assets");
    for dir in ["fonts", "icons", "weather", "weather-still"] { fs::create_dir_all(out.join(dir)).unwrap(); }
    for f in ["Vazirmatn.ttf", "Doran-Bold.ttf", "Inter.ttf", "Against.otf"] { copy(&assets.join(f), &out.join("fonts").join(f)); }
    copy(&assets.join("icon.svg"), &out.join("app-icon.svg"));   // the first-run screen and the sidebar
    copy(&assets.join("icon-minimal.svg"), &out.join("app-icon-minimal.svg"));   // the same in the light mode
    // new files in these folders run the copy again
    for dir in ["fluent", "meteocons"] { println!("cargo:rerun-if-changed={}", assets.join(dir).display()); }
    for e in fs::read_dir(assets.join("fluent")).unwrap().flatten() {
        let p = e.path();
        if p.extension().is_some_and(|x| x == "svg") { copy(&p, &out.join("icons").join(p.file_name().unwrap())); }
    }
    for e in fs::read_dir(assets.join("meteocons")).unwrap().flatten() {
        let p = e.path();
        if p.extension().is_some_and(|x| x == "svg") {
            copy(&p, &out.join("weather").join(p.file_name().unwrap()));
            let to = out.join("weather-still").join(p.file_name().unwrap());
            let text = still(&fs::read_to_string(&p).unwrap());
            if fs::read_to_string(&to).ok().as_deref() != Some(&text) { fs::write(&to, text).expect("still icon"); }
        }
    }
    println!("cargo:rerun-if-env-changed=WAQI_TOKEN");
    tauri_build::build()
}
