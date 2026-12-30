// Build against the same horizon-mod-package as horizon-port-pack.
use horizon_mod_package::{Content, Package};
use std::{env,fs,io::Write,path::Path};

fn check(path:&Path,id:&str)->Result<(),String> {
    let package=Package::read(path)?;
    if package.manifest.id!=id || package.is_native() || package.manifest.wasm.is_some(){
        return Err("Unexpected identity or executable module".into());
    }
    let content=Content::read(path,&package.manifest)?;
    if content.is_empty(){return Err("No loadable content".into())}
    Ok(())
}
fn run()->Result<(),String>{
    let args:Vec<_>=env::args_os().collect();
    if args.len()!=4{return Err("Usage: horizon-pack-content <folder> <output.hmod> <id>".into())}
    let root=Path::new(&args[1]);
    let dest=Path::new(&args[2]);
    let id=args[3].to_str().ok_or("Invalid id")?;
    check(root,id)?;
    let bytes=Package::pack_directory(root)?;
    let mut file=fs::File::create_new(dest).map_err(|e|e.to_string())?;
    let result=file.write_all(&bytes).and_then(|_|file.sync_all()).map_err(|e|e.to_string());
    drop(file);
    if let Err(e)=result.and_then(|_|check(dest,id)){
        let _=fs::remove_file(dest);
        return Err(e);
    }
    println!("{} {}",id,bytes.len());
    Ok(())
}
fn main(){ if let Err(msg)=run(){eprintln!("{msg}");std::process::exit(1)} }
