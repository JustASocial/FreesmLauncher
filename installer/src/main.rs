#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use sha2::{Digest, Sha256};
use std::{
    env,
    fs::{self, File},
    io::{self, Read, Seek, SeekFrom, Write},
    path::{Path, PathBuf},
    process::Command,
    sync::{
        atomic::{AtomicBool, Ordering},
        Mutex,
    },
};
use tauri::Emitter;

const MAGIC: &[u8; 8] = b"FHZSET01";
const MARKER: &str = ".freesm-horizon";
static INSTALLED: Mutex<Option<PathBuf>> = Mutex::new(None);
static RUNNING: AtomicBool = AtomicBool::new(false);

#[tauri::command]
fn default_path() -> String {
    if env::args_os().nth(1).is_some_and(|arg| arg == "--check-ui") {
        std::process::exit(0);
    }
    PathBuf::from(env::var_os("LOCALAPPDATA").unwrap_or_default())
        .join("Programs")
        .join("Freesm Horizon")
        .to_string_lossy()
        .to_string()
}

#[tauri::command]
async fn choose() -> Option<String> {
    tauri::async_runtime::spawn_blocking(|| {
        rfd::FileDialog::new().pick_folder().map(|dir| {
            let path = if dir.join(MARKER).is_file() {
                dir
            } else {
                dir.join("Freesm Horizon")
            };
            path.to_string_lossy().to_string()
        })
    })
    .await
    .ok()
    .flatten()
}

fn extract(target: &Path, progress: impl Fn(u32)) -> io::Result<()> {
    if !target.is_absolute() || target.file_name().is_none() || target.is_symlink() {
        return Err(io::Error::other("path"));
    }
    let parent = target.parent().ok_or_else(|| io::Error::other("path"))?;
    let existing = target.exists();
    let managed = target.join(MARKER).is_file() && target.join("freesmlauncher.exe").is_file();
    if existing && !managed && fs::read_dir(target)?.next().is_some() {
        return Err(io::Error::other("occupied"));
    }
    fs::create_dir_all(parent)?;
    let temp = tempfile::Builder::new()
        .prefix(".horizon-install-")
        .tempdir_in(parent)?;
    let stage = temp.path().join("new");
    fs::create_dir(&stage)?;
    let mut pkg = File::open(
        env::var_os("FH_INSTALLER_ARCHIVE")
            .map(PathBuf::from)
            .unwrap_or(env::current_exe()?),
    )?;
    let end = pkg.seek(SeekFrom::End(-48))?;
    let mut footer = [0; 48];
    pkg.read_exact(&mut footer)?;
    let length = u64::from_le_bytes(footer[..8].try_into().unwrap());
    if &footer[40..] != MAGIC || length == 0 || length > end {
        return Err(io::Error::other("package"));
    }
    pkg.seek(SeekFrom::Start(end - length))?;
    let mut zip = tempfile::tempfile_in(temp.path())?;
    let mut sha = Sha256::new();
    let mut buf = vec![0u8; 1024 * 1024];
    let mut bytes = 0;
    let mut reader = pkg.take(length);
    let mut last = 0;
    while bytes < length {
        let n = reader.read(&mut buf)?;
        if n == 0 {
            return Err(io::Error::other("package"));
        }
        sha.update(&buf[..n]);
        zip.write_all(&buf[..n])?;
        bytes += n as u64;
        let part = (bytes * 30 / length) as u32;
        if part != last {
            progress(part);
            last = part;
        }
    }
    if sha.finalize()[..] != footer[8..40] {
        return Err(io::Error::other("package"));
    }
    zip.rewind()?;
    let mut archive = zip::ZipArchive::new(zip)?;
    let count = archive.len();
    let total: u64 = (0..count)
        .map(|i| {
            archive
                .by_index_raw(i)
                .map(|f| f.size())
                .unwrap_or_default()
        })
        .sum();
    let mut written = 0;
    for i in 0..count {
        let mut entry = archive.by_index(i)?;
        let name = entry
            .enclosed_name()
            .ok_or_else(|| io::Error::other("package"))?;
        let rel = name
            .strip_prefix("HorizonPreview")
            .map_err(|_| io::Error::other("package"))?;
        if entry.is_symlink() || rel.to_string_lossy().contains(':') {
            return Err(io::Error::other("package"));
        }
        if entry.is_dir()
            || (managed && target.join("UserData").exists() && rel.starts_with("UserData"))
        {
            continue;
        }
        let path = stage.join(rel);
        fs::create_dir_all(path.parent().unwrap())?;
        let mut file = File::create_new(path)?;
        loop {
            let n = entry.read(&mut buf)?;
            if n == 0 {
                break;
            }
            file.write_all(&buf[..n])?;
            written += n as u64;
            let part = 30 + (written * 68 / total.max(1)) as u32;
            if last != part {
                progress(part);
                last = part;
            }
        }
    }
    if !stage.join("freesmlauncher.exe").is_file()
        || !stage.join("runtime/horizon-launcher.exe").is_file()
    {
        return Err(io::Error::other("package"));
    }
    fs::write(stage.join(MARKER), b"1")?;
    progress(99);
    if existing {
        // Keep the entire old tree outside the temporary directory, including on rollback failure.
        let backup = parent.join(format!(
            "Freesm-backup-{}",
            temp.path().file_name().unwrap().to_string_lossy()
        ));
        fs::rename(target, &backup)?;
        if let Err(e) = fs::rename(&stage, target) {
            fs::rename(&backup, target)?;
            return Err(e);
        }
        if managed && backup.join("UserData").exists() {
            if let Err(e) = fs::rename(backup.join("UserData"), target.join("UserData")) {
                fs::rename(target, &stage)?;
                fs::rename(&backup, target)?;
                return Err(e);
            }
        }
        if !managed {
            let _ = fs::remove_dir(&backup);
        }
    } else {
        fs::rename(stage, target)?;
    }
    progress(100);
    Ok(())
}

#[tauri::command]
async fn install(path: String, app: tauri::AppHandle) -> Result<(), String> {
    if RUNNING.swap(true, Ordering::SeqCst) {
        return Err("busy".into());
    }
    let result = tauri::async_runtime::spawn_blocking(move || {
        let dir = PathBuf::from(path);
        extract(&dir, |v| {
            let _ = app.emit("progress", v);
        })
        .map_err(|e| e.to_string())?;
        *INSTALLED.lock().unwrap() = Some(dir);
        Ok(())
    })
    .await;
    RUNNING.store(false, Ordering::SeqCst);
    result.map_err(|e| e.to_string())?
}

#[tauri::command]
fn launch() -> Result<(), String> {
    let dir = INSTALLED.lock().unwrap().clone().ok_or("path")?;
    Command::new(dir.join("freesmlauncher.exe"))
        .current_dir(dir)
        .spawn()
        .map_err(|e| e.to_string())?;
    Ok(())
}

fn main() {
    let mut args = env::args_os().skip(1);
    if args.next().is_some_and(|s| s == "--extract") {
        let Some(dir) = args.next() else {
            std::process::exit(2)
        };
        if let Err(err) = extract(Path::new(&dir), |_| {}) {
            eprintln!("{err}");
            std::process::exit(1);
        }
        return;
    }
    tauri::Builder::default()
        .on_window_event(|_, event| {
            if let tauri::WindowEvent::CloseRequested { api, .. } = event {
                if RUNNING.load(Ordering::SeqCst) {
                    api.prevent_close();
                }
            }
        })
        .invoke_handler(tauri::generate_handler![
            default_path,
            choose,
            install,
            launch
        ])
        .run(tauri::generate_context!())
        .expect("WebView2");
}
