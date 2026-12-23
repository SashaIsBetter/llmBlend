mod model;
mod physics;
mod precision;
mod project;
mod schema;
mod search;
use serde_json::{json, Value as V};
#[cfg(unix)]
use std::os::unix::net::{UnixListener, UnixStream};
#[cfg(windows)]
use std::os::windows::{io::FromRawHandle, process::CommandExt};
use std::{
    env, fs,
    io::{self, prelude::*, BufReader},
    path::Path,
    process::{Child, ChildStdout, Command, Stdio},
    time::{Duration, SystemTime, UNIX_EPOCH},
};
type ResultT<T> = Result<T, Box<dyn std::error::Error>>;
fn stamp() -> u128 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap()
        .as_nanos()
}
fn child(path: &str) -> Command {
    #[cfg(unix)]
    let path = env::current_exe()
        .expect("runtime executable")
        .parent()
        .unwrap()
        .join(path.trim_start_matches("app/").trim_end_matches(".exe"));
    let mut c = Command::new(path);
    #[cfg(windows)]
    c.creation_flags(0x08000000);
    c.stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null());
    if env::var_os("LLMBLEND_DIAGNOSTICS").is_some() {
        c.stderr(Stdio::inherit());
    }
    c
}
#[cfg(windows)]
fn pipe() -> String {
    use std::hash::{DefaultHasher, Hash, Hasher};
    let mut hash = DefaultHasher::new();
    env::current_dir().unwrap().hash(&mut hash);
    format!(r"\\.\pipe\llmblend-v1-{}", hash.finish())
}
#[cfg(unix)]
fn pipe() -> String {
    "data/.llmblend.sock".into()
}
#[cfg(unix)]
fn connect(name: &str) -> io::Result<UnixStream> {
    UnixStream::connect(name)
}
#[cfg(windows)]
fn connect(name: &str) -> io::Result<fs::File> {
    fs::OpenOptions::new().read(true).write(true).open(name)
}
#[derive(serde::Deserialize, serde::Serialize)]
#[serde(deny_unknown_fields)]
struct Request {
    version: u8,
    id: String,
    op: String,
    args: V,
}
fn run() -> ResultT<()> {
    #[cfg(windows)]
    use windows_sys::Win32::{Foundation::*, Storage::FileSystem::*, System::Pipes::*};
    #[cfg(windows)]
    let name = pipe().encode_utf16().chain([0]).collect::<Vec<_>>();
    #[cfg(unix)]
    let (_lock, listener) = {
        use std::os::unix::fs::PermissionsExt;
        let lock = fs::File::create("data/.runtime.lock")?;
        lock.try_lock()?;
        let _ = fs::remove_file(pipe());
        let listener = UnixListener::bind(pipe())?;
        fs::set_permissions(pipe(), fs::Permissions::from_mode(0o600))?;
        (lock, listener)
    };
    let mut rt = None;
    loop {
        #[cfg(windows)]
        let raw = unsafe {
            CreateNamedPipeW(
                name.as_ptr(),
                PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                PIPE_REJECT_REMOTE_CLIENTS,
                1,
                65536,
                65536,
                1000,
                std::ptr::null(),
            )
        };
        #[cfg(windows)]
        if raw == INVALID_HANDLE_VALUE {
            return Err(io::Error::last_os_error().into());
        }
        #[cfg(windows)]
        let mut file = unsafe { fs::File::from_raw_handle(raw) };
        if rt.is_none() {
            rt = Some(project::Runtime::new()?)
        }
        #[cfg(unix)]
        let mut file = listener.accept()?.0;
        #[cfg(windows)]
        if unsafe { ConnectNamedPipe(raw, std::ptr::null_mut()) } == 0
            && unsafe { GetLastError() } != ERROR_PIPE_CONNECTED
        {
            continue;
        }
        let mut line = String::new();
        if BufReader::new(&file)
            .take(16000000)
            .read_line(&mut line)
            .is_err()
        {
            continue;
        }
        let mut id = String::new();
        let mut shutdown = false;
        let start = std::time::Instant::now();
        let result = (|| -> ResultT<V> {
            let q: Request = serde_json::from_str(&line)?;
            id = q.id;
            if q.version != 1 {
                return Err("protocol version".into());
            }
            let op = q.op;
            if op == "runtime.stop" {
                if rt.as_ref().unwrap().busy() {
                    return Err("jobs running".into());
                }
                shutdown = true;
                return Ok(json!({"stopped":true}));
            }
            let res = rt.as_mut().unwrap().call(&op, q.args);
            if let Ok(mut log) = fs::OpenOptions::new()
                .append(true)
                .create(true)
                .open("data/runtime.log")
            {
                let _ = writeln!(
                    log,
                    "{} {} {} {}us",
                    stamp(),
                    op,
                    res.is_ok(),
                    start.elapsed().as_micros()
                );
            }
            res
        })();
        let response = match result {
            Ok(v) => json!({"id":id,"version":1,"result":v}),
            Err(e) => json!({"id":id,"version":1,"error":{"message":e.to_string()}}),
        };
        let _ = writeln!(file, "{response}");
        #[cfg(windows)]
        unsafe {
            FlushFileBuffers(raw);
            DisconnectNamedPipe(raw);
        }
        if shutdown {
            #[cfg(unix)]
            let _ = fs::remove_file(pipe());
            return Ok(());
        }
    }
}
fn send(op: &str, args: V) -> ResultT<V> {
    schema::validate(op, &args)?;
    let id = stamp().to_string();
    let req = Request {
        version: 1,
        id,
        op: op.into(),
        args,
    };
    let data = serde_json::to_vec(&req)?;
    if data.len() > 15999998 {
        return Err("request too large".into());
    }
    let name = pipe();
    for i in 0..6000 {
        match connect(&name) {
            Ok(mut file) => {
                file.write_all(&data)?;
                file.write_all(b"\n")?;
                let mut line = String::new();
                BufReader::new(file).read_line(&mut line)?;
                let mut reply: V = serde_json::from_str(&line)?;
                if reply["id"] != req.id {
                    return Err("invalid response".into());
                }
                if let Some(msg) = reply["error"]["message"].as_str() {
                    return Err(msg.to_owned().into());
                }
                return Ok(reply["result"].take());
            }
            Err(e)
                if matches!(
                    e.kind(),
                    io::ErrorKind::NotFound | io::ErrorKind::ConnectionRefused
                ) && i % 500 == 0 =>
            {
                child("app/llmblend.exe").arg("serve").spawn()?;
            }
            Err(e)
                if e.raw_os_error() == Some(231)
                    || matches!(
                        e.kind(),
                        io::ErrorKind::NotFound | io::ErrorKind::ConnectionRefused
                    ) => {}
            Err(e) => return Err(e.into()),
        }
        std::thread::sleep(Duration::from_millis(10))
    }
    Err("runtime busy".into())
}
fn mcp() -> ResultT<()> {
    use base64::{engine::general_purpose::STANDARD, Engine};
    for line in io::stdin().lock().lines() {
        let req: V = match serde_json::from_str(&line?) {
            Ok(v) => v,
            Err(_) => {
                println!(
                    "{}",
                    json!({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Invalid JSON"}})
                );
                continue;
            }
        };
        if req.get("id").is_none() {
            continue;
        }
        let p = &req["params"];
        let mut res = json!({"jsonrpc":"2.0","id":req["id"]});
        res["result"] = match req["method"].as_str().unwrap_or("") {
            "initialize" => {
                let ver = match p["protocolVersion"].as_str() {
                    Some(v @ ("2024-11-05" | "2025-03-26" | "2025-06-18" | "2025-11-25")) => v,
                    _ => "2025-06-18",
                };
                json!({"instructions":"Native scene lengths are metres, XYZ rotations degrees, Z up. Never invent missing dimensions. Use precision.create with explicit units and a reference, then measure.scene, measure.pair and measure.verify. Use project.preview before project.batch with the same checks and revision. Surface gap zero may mean overlap. Verify overlap_volume separately. Tolerances are required. Only replace saved constraints when requested. Use poly.inspect fingerprints for cage and multires edits. Use geometry.topology fingerprints for uv.atlas and uv.inspect strict=true before baking. Call procedural.catalog for graph nodes. Inspect geometry.faces or sculpt.inspect in local coordinates and guard indexed edits with fingerprint. Use inspect in project.preview to check topology, layers and graph diagnostics before committing.","protocolVersion":ver,"capabilities":{"tools":{}},"serverInfo":{"name":"llmblend","version":env!("CARGO_PKG_VERSION")}})
            }
            "ping" => json!({}),
            "tools/list" => json!({"tools":schema::catalog()}),
            "tools/call" => {
                let op = p["name"].as_str().unwrap_or("");
                let op = if op == "runtime.stop" { "" } else { op };
                match send(op, p.get("arguments").cloned().unwrap_or(json!({}))) {
                    Ok(v) => {
                        let mut parts = vec![json!({"type":"text","text":v.to_string()})];
                        if op == "uv.bake" {
                            parts.push(json!({"type":"image","mimeType":"image/png","data":v["png_base64"]}));
                        }
                        if op == "render.image" {
                            if let Some(path) = v["path"].as_str() {
                                if let Ok(buf) = fs::read(path) {
                                    if buf.len() < 5000000 {
                                        parts.push(json!({"type":"image","mimeType":"image/png","data":STANDARD.encode(buf)}))
                                    }
                                }
                            }
                        }
                        json!({"content":parts,"isError":false})
                    }
                    Err(e) => {
                        json!({"content":[{"type":"text","text":e.to_string()}],"isError":true})
                    }
                }
            }
            _ => {
                res["error"] = json!({"code":-32601,"message":"Unknown method"});
                println!("{res}");
                continue;
            }
        };
        println!("{res}");
        io::stdout().flush()?;
    }
    Ok(())
}
fn main() -> ResultT<()> {
    let exe = env::current_exe()?;
    let bin = exe.parent().unwrap();
    if cfg!(target_os = "macos") && bin.ends_with("Contents/MacOS") {
        let home = if let Some(location) = env::var_os("LLMBLEND_HOME") {
            location.into()
        } else {
            std::path::PathBuf::from(env::var_os("HOME").ok_or("missing user home")?)
                .join("Library/Application Support/llmBlend")
        };
        fs::create_dir_all(&home)?;
        env::set_current_dir(&home)?;
        env::set_var("LLMBLEND_HOME", env::current_dir()?);
        let resources = bin.parent().unwrap().join("Resources");
        if env::args_os()
            .skip(1)
            .all(|a| a.to_string_lossy().starts_with("-psn_"))
        {
            fs::create_dir_all("data")?;
            // Avoid invoking the system Python shim on Macs without developer tools.
            let python = ["/opt/homebrew/bin/python3", "/usr/local/bin/python3"]
                .into_iter()
                .find(|p| Path::new(p).is_file())
                .or_else(|| {
                    Command::new("/usr/bin/xcode-select")
                        .arg("-p")
                        .output()
                        .ok()
                        .filter(|result| result.status.success())
                        .map(|_| "/usr/bin/python3")
                });
            if let Some(python) = python {
                let _ = Command::new(python)
                    .arg("-I")
                    .arg(resources.join("update.py"))
                    .env(
                        "PATH",
                        "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin",
                    )
                    .status();
            }
            let status = Command::new(&exe)
                .args(["viewer.control", r#"{"focus":true}"#])
                .status()?;
            if !status.success() {
                return Err("Studio launch failed".into());
            }
            return Ok(());
        }
        if !Path::new("permissions.json").exists() {
            let bytes = fs::read(resources.join("permissions.json"))?;
            match fs::OpenOptions::new()
                .write(true)
                .create_new(true)
                .open("permissions.json")
            {
                Ok(mut f) => f.write_all(&bytes)?,
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => {}
                Err(e) => return Err(e.into()),
            }
        }
    } else {
        env::set_current_dir(bin.parent().unwrap())?;
    }
    fs::create_dir_all("data")?;
    let mut args = env::args().skip(1);
    match args.next().as_deref().unwrap_or("serve") {
        "serve" => run()?,
        "mcp" => mcp()?,
        "tools" => println!("{}", serde_json::to_string_pretty(&schema::catalog())?),
        op => {
            let mut arg = args.next().unwrap_or("{}".into());
            if arg == "-" {
                arg.clear();
                io::stdin().read_to_string(&mut arg)?;
            }
            println!("{}", send(op, serde_json::from_str(&arg)?)?)
        }
    }
    Ok(())
}
