#![windows_subsystem = "windows"]
// The GNU WebView2 bindings import WebView2Loader.dll. Start the bundled Tauri
// program beside its matching loader, never beside an arbitrary downloaded DLL.
use std::{env,fs,io,process::Command};

fn run() -> io::Result<i32> {
    let source = env::current_exe()?;
    let root = env::temp_dir().join(format!("freesm-{}-{}",std::process::id(),
        std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
    fs::create_dir(&root)?;
    let exe = root.join("FreesmSetup.exe");
    let loader = root.join("WebView2Loader.dll");
    let status = (|| {
        fs::write(&exe,include_bytes!(env!("FH_UI")))?;
        fs::write(&loader,include_bytes!(env!("FH_LOADER")))?;
        Command::new(&exe).env("FH_INSTALLER_ARCHIVE",source).current_dir(&root)
            .args(env::args_os().skip(1)).status()
    })();
    let _=fs::remove_file(exe);
    let _=fs::remove_file(loader);
    let _=fs::remove_dir(root);
    Ok(status?.code().unwrap_or(1))
}

fn main() {
    std::process::exit(run().unwrap_or(1));
}
