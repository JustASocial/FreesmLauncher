//! Compact the official Horizon index without modifying the signed source.
use serde_json::{json,Value};
use std::{env,fs,io};
fn main()->Result<(),Box<dyn std::error::Error>>{
    let path=env::args_os().nth(1).ok_or("expected an index path")?;
    if fs::metadata(&path)?.len()>128*1024*1024{return Err("index too large".into())}
    let mut index:Value=serde_json::from_slice(&fs::read(path)?)?;
    let projects=index["projects"].as_array_mut().ok_or("missing projects")?;
    for p in projects.iter_mut(){
        let obj=p.as_object_mut().ok_or("invalid project")?;
        obj.retain(|k,_|matches!(k.as_str(),"id"|"name"|"kind"|"authors"|"summary"|"icon"|"versions"));
        if let Some(versions)=obj.get_mut("versions").and_then(Value::as_array_mut){
            let mut games=Vec::new();
            for v in versions.iter(){
                if let Some(game)=v["game"].as_str(){
                    let version=json!({"game":game});
                    if !games.contains(&version){games.push(version);}
                }
            }
            *versions=games;
        }
    }
    serde_json::to_writer(io::stdout().lock(),projects)?;
    Ok(())
}
