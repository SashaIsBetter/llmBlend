use super::*;
use std::collections::HashMap;
use std::sync::{Arc, Mutex};
#[cfg(windows)]
use windows_sys::Win32::Storage::FileSystem::{
    MoveFileExW, MOVEFILE_REPLACE_EXISTING, MOVEFILE_WRITE_THROUGH,
};
pub fn empty(name: &str) -> V {
    json!({"version":1,"name":name,"objects":{},"materials":{},"history":[]})
}
fn merge(dst: &mut V, src: &V) {
    for (k, v) in src.as_object().unwrap() {
        if k != "id" {
            dst[k] = v.clone()
        }
    }
}
fn edit(engine: &mut Engine, doc: &mut V, op: &str, mut a: V) -> ResultT<()> {
    schema::validate(op, &a)?;
    let id = a["id"].as_str().unwrap_or("").to_owned();
    let objects = &mut doc["objects"];
    match op {
        "rig.solve" => {
            let mut result = engine.eval(doc, op, &a)?;
            doc["objects"][&id]["bones"] = result["bones"].take();
        }
        "rig.retarget" => {
            let src = objects[a["source"].as_str().unwrap()]["bones"]
                .as_array()
                .ok_or("missing source rig")?
                .clone();
            let dst = objects[&id]["bones"]
                .as_array_mut()
                .ok_or("missing target rig")?;
            for row in a["pairs"].as_array().unwrap() {
                let from = src
                    .get(row[0].as_u64().ok_or("source index")? as usize)
                    .ok_or("source bone")?;
                let to = dst
                    .get_mut(row[1].as_u64().ok_or("target index")? as usize)
                    .ok_or("target bone")?;
                for field in ["keys", "rotation"] {
                    to[field] = from[field].clone();
                }
            }
        }
        "animation.track" => {
            if !objects[&id].is_object() {
                return Err("unknown object".into());
            }
            let mode = a["interpolation"].as_str().unwrap_or("linear");
            if !matches!(mode, "linear" | "step" | "smooth" | "cubic") {
                return Err("bad interpolation".into());
            }
            if a["period"].as_f64().unwrap_or(0.) < 0. {
                return Err("negative period".into());
            }
            for key in a["keys"].as_array().unwrap() {
                if !key["frame"].is_number() {
                    return Err("missing frame".into());
                }
                schema::validate_fields("animation.add_keyframe", key, true)?;
            }
            objects[&id]["keys"] = a["keys"].clone();
            objects[&id]["interpolation"] = json!(mode);
            objects[&id]["period"] = a["period"].clone();
        }
        "composite.set" => doc["composite"] = a,
        "drawing.set" => doc["drawing"] = a["layers"].take(),
        "poly.import_obj" => {
            let mut points = vec![];
            let mut faces = vec![];
            for line in a["text"].as_str().unwrap().lines() {
                let mut fields = line.split('#').next().unwrap().split_whitespace();
                match fields.next() {
                    Some("v") => {
                        let xyz = fields
                            .map(str::parse::<f64>)
                            .collect::<Result<Vec<_>, _>>()?;
                        if xyz.len() != 3 || xyz.iter().any(|x| !x.is_finite()) {
                            return Err("expected three coordinates".into());
                        }
                        points.push(xyz);
                    }
                    Some("f") => {
                        let mut face = vec![];
                        for field in fields {
                            let n = field.split('/').next().unwrap().parse::<i64>()?;
                            if n == 0 || n < -(points.len() as i64) || n > points.len() as i64 {
                                return Err("bad OBJ index".into());
                            }
                            face.push(if n < 0 {
                                points.len() as i64 + n
                            } else {
                                n - 1
                            });
                        }
                        faces.push(face);
                    }
                    Some("vt" | "vn" | "g" | "o" | "s" | "mtllib" | "usemtl") | None => {}
                    _ => return Err("unsupported OBJ record".into()),
                }
            }
            a.as_object_mut().unwrap().remove("text");
            a["vertices"] = json!(points);
            a["faces"] = json!(faces);
            return edit(engine, doc, "poly.create", a);
        }
        "material.graph" => {
            if !doc["materials"][&id].is_object() {
                return Err("missing material".into());
            }
            a.as_object_mut().unwrap().remove("id");
            doc["materials"][&id]["graph"] = a;
        }
        "light.rig" => doc["lights"] = a["lights"].take(),
        "simulation.bake" => {
            if doc.get("dynamics").is_none() {
                return Err("configure physics first".into());
            }
            let mut input = doc.clone();
            input["dynamics"].as_object_mut().unwrap().remove("cache");
            let bake = engine.eval(&input, op, &a)?;
            if a.get("expected_sha256").is_some() && a["expected_sha256"] != bake["sha256"] {
                return Err("baked frame checksum differs from preview".into());
            }
            doc["dynamics"]["cache"] = bake;
        }
        "fluid.surface" => {
            let new = a["new_id"].as_str().unwrap();
            if objects.get(new).is_some() {
                return Err("duplicate object".into());
            }
            let result = engine.eval(doc, op, &a)?;
            doc["objects"][new] = result;
        }
        _ if physics::TOOLS.iter().any(|t| t.0 == op) && !model::inspection(op) => {
            physics::edit(doc, op, a)?
        }
        "geometry.bake" => {
            let new = a["new_id"].as_str().unwrap();
            if objects.get(new).is_some() {
                return Err("duplicate object".into());
            }
            let src = objects.get(&id).ok_or("missing object")?.clone();
            let mut baked = engine.eval(doc, "bake", &a)?;
            for key in ["position", "rotation", "scale", "parent", "material"] {
                if let Some(v) = src.get(key) {
                    baked[key] = v.clone()
                }
            }
            doc["objects"][new] = baked;
        }
        _ if model::inspection(op) => return Err("put inspections in inspect, not steps".into()),
        _ if op.starts_with("poly.")
            || op.starts_with("multires.")
            || op.starts_with("retopo.")
            || (op.starts_with("uv.") && op != "uv.unwrap") =>
        {
            let key = a["new_id"].as_str().unwrap_or(&id).to_string();
            if matches!(op, "poly.create" | "retopo.create") && objects.get(&key).is_some() {
                return Err("duplicate object".into());
            }
            let result = engine.eval(doc, op, &a)?;
            doc["objects"][&key] = result;
        }
        _ if model::TOOLS.iter().any(|t| t.0 == op) => model::apply(objects, op, a)?,
        "precision.create" => {
            if objects.get(&id).is_some() {
                return Err("duplicate object".into());
            }
            objects[&id] = precision::create(&a)?;
        }
        "precision.fit" | "precision.align" => {
            let result = engine.eval(doc, op, &a)?;
            merge(&mut doc["objects"][&id], &result);
        }
        "precision.frame" => {
            a["unit"] = json!("m");
            doc["camera"] = engine.eval(doc, op, &a)?;
        }
        "precision.lock" => doc["constraints"] = a,
        "precision.unlock" => {
            doc.as_object_mut().unwrap().remove("constraints");
        }
        "project.create" => *doc = empty(a["name"].as_str().unwrap()),
        "geometry.create_mesh" | "geometry.extrude" | "geometry.create_curve" => {
            if op == "geometry.create_curve" {
                a["kind"] = json!("curve")
            }
            if !objects[&id].is_null() {
                return Err("duplicate object".into());
            }
            if op == "geometry.extrude" {
                a["kind"] = json!("extrude")
            }
            a.as_object_mut().unwrap().remove("id");
            objects[&id] = a;
        }
        "material.create" | "material.modify" => {
            let mat = &mut doc["materials"][&id];
            if mat.is_null() != (op == "material.create") {
                return Err("material already exists or missing".into());
            }
            merge(mat, &a);
            if !matches!(
                mat["texture"].as_str(),
                None | Some("" | "checker" | "bands")
            ) {
                return Err("unknown texture".into());
            }
            for k in ["metallic", "roughness"] {
                if !(0.0..=1.0).contains(&mat[k].as_f64().unwrap_or(0.)) {
                    return Err("expected 0 to 1".into());
                }
            }
        }
        "render.set_camera" => doc["camera"] = a,
        "light.set" => doc["light"] = a,
        _ => {
            if objects[&id].is_null() {
                return Err("missing object".into());
            }
            let o = &mut objects[&id];
            match op {
                "scene.modify" | "simulation.configure" | "uv.unwrap" => {
                    if o["kind"] == "cage"
                        && ["vertices", "faces", "source", "kind"]
                            .iter()
                            .any(|k| a.get(k).is_some())
                    {
                        return Err("use poly.edit for cage geometry".into());
                    }
                    merge(o, &a)
                }
                "rig.bind" => {
                    o["weights"] = json!([]);
                    merge(o, &a)
                }
                "scene.delete_object" => {
                    objects.as_object_mut().unwrap().remove(&id);
                }
                "scene.duplicate_object" => {
                    let new = a["new_id"].as_str().unwrap();
                    if !objects[new].is_null() {
                        return Err("duplicate object".into());
                    }
                    objects[new] = objects[&id].clone();
                }
                "animation.add_keyframe" => {
                    if o["keys"].is_null() {
                        o["keys"] = json!([])
                    }
                    o["keys"].as_array_mut().ok_or("keys")?.push(a);
                }
                _ if op.starts_with("geometry.") && op != "geometry.inspect"
                    || op == "sculpt.apply_brush"
                    || op == "sculpt.smooth" =>
                {
                    a["type"] = json!(if op == "sculpt.apply_brush" {
                        "brush"
                    } else {
                        op.split('.').nth(1).unwrap()
                    });
                    if o["modifiers"].is_null() {
                        o["modifiers"] = json!([])
                    }
                    o["modifiers"].as_array_mut().ok_or("modifiers")?.push(a);
                }
                _ => return Err("expected scene edit".into()),
            }
        }
    }
    Ok(())
}
fn persist(path: &str, value: &V, replace: bool) -> ResultT<()> {
    let tmp = format!("data/{}.tmp", stamp());
    let mut f = fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&tmp)?;
    serde_json::to_writer(&mut f, value)?;
    f.sync_all()?;
    drop(f);
    #[cfg(unix)]
    {
        if replace {
            fs::rename(&tmp, path)?;
        } else {
            let result = fs::hard_link(&tmp, path);
            let _ = fs::remove_file(&tmp);
            result?;
        }
    }
    #[cfg(windows)]
    {
        let wide = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<_>>();
        let flags = MOVEFILE_WRITE_THROUGH
            | if replace {
                MOVEFILE_REPLACE_EXISTING
            } else {
                0
            };
        if unsafe { MoveFileExW(wide(&tmp).as_ptr(), wide(path).as_ptr(), flags) } == 0 {
            let err = io::Error::last_os_error();
            let _ = fs::remove_file(tmp);
            return Err(err.into());
        }
    }
    Ok(())
}
fn read(path: &str) -> ResultT<V> {
    let m = fs::symlink_metadata(path)?;
    if !m.is_file() || m.len() > 64000000 {
        return Err("invalid project file".into());
    }
    Ok(serde_json::from_slice(&fs::read(path)?)?)
}
#[derive(Default)]
struct Engine(Option<(Child, BufReader<ChildStdout>)>, Option<V>);
impl Engine {
    fn eval(&mut self, doc: &V, op: &str, a: &V) -> ResultT<V> {
        let gpu = matches!(op, "render" | "render.audit")
            && matches!(
                a["backend"].as_str(),
                Some("gpu" | "auto" | "dxr" | "metal")
            );
        let compare = gpu
            && (a["verify"] == true || a.get("max_error").is_some() || a.get("max_rmse").is_some());
        // Keep comparison jobs out of the long-lived interactive GPU context.
        if compare {
            let mut separate = Engine::default();
            return separate.exchange(doc, op, a, true);
        }
        self.exchange(
            doc,
            op,
            a,
            gpu || op == "render.device" || op == "simulation.bake",
        )
    }
    fn exchange(&mut self, doc: &V, op: &str, a: &V, timed: bool) -> ResultT<V> {
        let timeout = a["timeout_seconds"].as_u64().unwrap_or(120);
        if timed && !(1..=3600).contains(&timeout) {
            return Err("timeout_seconds must be 1..3600".into());
        }
        if self.0.is_none() {
            let mut p = child("app/engine.exe")
                .stdin(Stdio::piped())
                .stdout(Stdio::piped())
                .spawn()?;
            let reader = BufReader::new(p.stdout.take().unwrap());
            self.0 = Some((p, reader))
        }
        let ext = match op {
            "render" => "png",
            "encode" => "mp4",
            "glb" => "glb",
            "stl" => "stl",
            _ => "obj",
        };
        let path = env::current_dir()?.join(format!("data/output-{}.{ext}", stamp()));
        let cached = self.1.as_ref() == Some(doc);
        let mut req = json!({"reuse":cached,"op":op,"args":a,"path":path});
        if !cached {
            req["scene"] = doc.clone();
        }
        let mut bytes = serde_json::to_vec(&req)?;
        bytes.push(b'\n');
        let (p, r) = self.0.as_mut().unwrap();
        let mut line = String::new();
        let mut expired = false;
        let ok = p.stdin.as_mut().unwrap().write_all(&bytes).is_ok()
            && if timed {
                std::thread::scope(|scope| {
                    let (tx, rx) = std::sync::mpsc::channel();
                    let line_ref = &mut line;
                    scope.spawn(move || {
                        let _ = tx.send(r.read_line(line_ref).unwrap_or(0));
                    });
                    match rx.recv_timeout(Duration::from_secs(timeout)) {
                        Ok(n) => n > 0,
                        Err(_) => {
                            expired = true;
                            let _ = p.kill();
                            false
                        }
                    }
                })
            } else {
                r.read_line(&mut line).unwrap_or(0) > 0
            };
        if !ok {
            if let Some((mut worker, _)) = self.0.take() {
                if expired || worker.try_wait()?.is_none() {
                    let _ = worker.kill();
                }
                let status = worker.wait();
                if env::var_os("LLMBLEND_DIAGNOSTICS").is_some() {
                    eprintln!("Engine stopped during {op}: {status:?}");
                }
            }
            self.1 = None;
            if expired {
                return Err("render timeout, worker reset".into());
            }
            return Err("engine stopped, changes discarded".into());
        }
        if !cached {
            self.1 = None;
        }
        let mut res: V = serde_json::from_str(&line)?;
        if let Some(e) = res["error"].as_str() {
            return Err(e.to_owned().into());
        }
        if !cached {
            self.1 = Some(req["scene"].take());
        }
        Ok(res["ok"].take())
    }
}
impl Drop for Engine {
    fn drop(&mut self) {
        if let Some((p, _)) = &mut self.0 {
            let _ = p.kill();
            let _ = p.wait();
        }
    }
}
type Jobs = Arc<Mutex<HashMap<String, V>>>;
pub struct Runtime {
    doc: V,
    undo: Vec<V>,
    redo: Vec<V>,
    engine: Engine,
    viewer: Option<Child>,
    jobs: Jobs,
    revision: u64,
}
const LIVE: &str = "data/active.llmb";
impl Runtime {
    fn validate_load(engine: &mut Engine, doc: &V) -> ResultT<()> {
        engine.eval(doc, "check", &V::Null)?;
        if let Some(lock) = doc.get("constraints") {
            if engine.eval(doc, "measure.verify", lock)?["pass"] != true {
                return Err("saved dimensional checks failed".into());
            }
        }
        Ok(())
    }
    pub fn new() -> ResultT<Self> {
        let mut engine = Engine::default();
        let doc = if Path::new(LIVE).exists() {
            read(LIVE)
                .and_then(|d| {
                    Self::validate_load(&mut engine, &d)?;
                    Ok(d)
                })
                .or_else(|_| read("data/backup.llmb"))?
        } else {
            empty("Untitled")
        };
        Self::validate_load(&mut engine, &doc)?;
        persist(LIVE, &doc, true)?;
        Ok(Self {
            doc,
            engine,
            undo: vec![],
            redo: vec![],
            viewer: None,
            jobs: Default::default(),
            revision: (stamp() / 1000) as u64,
        })
    }
    fn submit(&self, a: &V) -> ResultT<V> {
        let start = a["start"]
            .as_i64()
            .unwrap_or(a["frame"].as_i64().unwrap_or(0));
        let end = a["end"].as_i64().unwrap_or(start);
        if start < 0 || end > 1000000 || end < start || end - start >= 240 {
            return Err("expected 1 to 240 frames".into());
        }
        let id = stamp().to_string();
        let jobs = self.jobs.clone();
        let mut lock = jobs.lock().unwrap();
        if lock.values().filter(|j| j["state"] == "running").count() >= 2 {
            return Err("both workers busy".into());
        }
        lock.insert(
            id.clone(),
            json!({"state":"running","paths":[],"frames":[],"total":end-start+1}),
        );
        drop(lock);
        let doc = self.doc.clone();
        let mut args = a.clone();
        let key = id.clone();
        std::thread::spawn(move || {
            let mut worker = Engine::default();
            for i in start..=end {
                if jobs.lock().unwrap()[&key]["state"] == "cancelled" {
                    break;
                }
                args["frame"] = json!(i);
                let result = worker.eval(&doc, "render", &args);
                let mut l = jobs.lock().unwrap();
                let job = l.get_mut(&key).unwrap();
                match result {
                    Ok(v) => {
                        job["paths"].as_array_mut().unwrap().push(v["path"].clone());
                        job["frames"]
                            .as_array_mut()
                            .unwrap()
                            .push(json!({"frame":i,"compute":v["compute"],"sha256":v["sha256"],"width":v["width"],"height":v["height"]}));
                    }
                    Err(e) => {
                        job["state"] = json!("failed");
                        job["error"] = json!(e.to_string());
                        break;
                    }
                }
                if i == end && job["state"] == "running" {
                    job["state"] = json!("done")
                }
            }
        });
        Ok(json!({"id":id}))
    }
    pub fn busy(&self) -> bool {
        self.jobs
            .lock()
            .unwrap()
            .values()
            .any(|j| j["state"] == "running")
    }
    pub fn call(&mut self, op: &str, a: V) -> ResultT<V> {
        schema::validate(op, &a)?;
        let id = a["id"].as_str().unwrap_or("");
        let name = a["name"].as_str().unwrap_or("");
        let permission = match op {
            "studio.status" | "agent.unwrap" | "agent.retopology" | "agent.simulate" => "read",
            "render.device" | "render.audit" => "render",
            _ if model::inspection(op) => "read",
            _ if op.starts_with("measure.") => "read",
            "render.image" | "render.submit" => "render",
            "viewer.open" | "viewer.close" | "viewer.control" => "viewer",
            "project.export" | "sequence.export" => "export",
            "reference.calibrate"
            | "project.preview"
            | "measure.scene"
            | "measure.object"
            | "measure.pair"
            | "measure.verify" => "read",
            "scene.validate" | "scene.list_objects" | "project.inspect" | "geometry.inspect"
            | "geometry.vertices" | "material.inspect" | "project.list" | "project.compare"
            | "project.history" | "job.status" | "job.verify" => "read",
            _ => "write",
        };
        if Path::new("permissions.json").try_exists()? {
            let policy = read("permissions.json")?;
            let audit = a["inspect"]
                .as_array()
                .is_some_and(|items| items.iter().any(|i| i["op"] == "render.audit"));
            if policy["read"] != true
                || policy[permission] != true
                || (audit && policy["render"] != true)
            {
                return Err(format!("disabled by permissions.json: {permission}").into());
            }
        }
        if matches!(op, "studio.status" | "studio.auto_update") {
            let exe = env::current_exe()?;
            let bin = exe.parent().unwrap();
            let manifest = if bin.ends_with("Contents/MacOS") {
                bin.parent().unwrap().join("Resources/release.json")
            } else {
                bin.parent().unwrap().join("release.json")
            };
            let meta = if manifest.is_file() {
                read(manifest.to_str().ok_or("release path")?)?
            } else {
                V::Null
            };
            let managed =
                meta["repo"].as_str().is_some_and(|s| !s.is_empty()) && !Path::new(".git").exists();
            if op == "studio.auto_update" {
                if !managed {
                    return Err("requires an installed GitHub release".into());
                }
                persist("data/update-settings.json", &a, true)?;
            }
            let enabled = read("data/update-settings.json").unwrap_or(json!({"enabled":true}))
                ["enabled"]
                == true
                && !Path::new("updates.off").exists();
            return Ok(
                json!({"version":env!("CARGO_PKG_VERSION"),"os":env::consts::OS,"arch":env::consts::ARCH,
                "release":meta,"managed":managed,"auto_update":managed&&enabled,
                "last_update":read("data/update-status.json").ok(),
                "viewer":self.viewer.as_mut().is_some_and(|v|matches!(v.try_wait(),Ok(None))),
                "jobs_running":self.busy(),"undo":self.undo.len(),"redo":self.redo.len()}),
            );
        }
        let path = format!("data/project-{name}.llmb");
        let snap = format!("data/checkpoint-{name}.llmb");
        if op == "agent.simulate" {
            return physics::search(self, &a);
        }
        if op == "agent.unwrap" || op == "agent.retopology" {
            return search::optimize(self, op, &a);
        }
        if op == "procedural.catalog" {
            return Ok(model::catalog());
        }
        if model::inspection(op) {
            let mut result = self.engine.eval(&self.doc, op, &a)?;
            result["revision"] = json!(self.revision);
            return Ok(result);
        }
        if op == "reference.calibrate" {
            return precision::calibrate(&a);
        }
        if op == "measure.audit" {
            let mut missing = vec![];
            let mut labels = json!({});
            for (key, o) in self.doc["objects"].as_object().unwrap() {
                if let Some(label) = o["specification"]["reference"].as_str() {
                    labels[key] = json!(label)
                } else {
                    missing.push(key.clone())
                }
            }
            let checks = if let Some(lock) = self.doc.get("constraints") {
                self.engine.eval(&self.doc, "measure.verify", lock)?
            } else {
                V::Null
            };
            return Ok(
                json!({"revision":self.revision,"missing_references":missing,"source_labels":labels,"saved_verification":checks,"native_unit":"m"}),
            );
        }
        if op.starts_with("measure.") {
            let mut result = self.engine.eval(&self.doc, op, &a)?;
            result["revision"] = json!(self.revision);
            return Ok(result);
        }
        let mut next = self.doc.clone();
        match op {
            "project.inspect" => {
                if let Some(d) = next.get_mut("dynamics").and_then(V::as_object_mut) {
                    d.remove("cache");
                }
                for o in next["objects"].as_object_mut().unwrap().values_mut() {
                    if let Some(o) = o.as_object_mut() {
                        o.remove("vertices");
                        o.remove("faces");
                        o.remove("weights");
                        o.remove("detail_layers");
                        o.remove("atlases");
                    }
                }
                next["revision"] = json!(self.revision);
                return Ok(next);
            }
            "project.history" => {
                let viewing = self
                    .viewer
                    .as_mut()
                    .is_some_and(|v| matches!(v.try_wait(), Ok(None)));
                return Ok(
                    json!({"operations":next["history"],"undo":self.undo.len(),"redo":self.redo.len(),"viewer":viewing,"busy":self.busy()}),
                );
            }
            "project.list" => {
                return Ok(json!(fs::read_dir("data")?
                    .flatten()
                    .filter_map(|e| {
                        let n = e.file_name().into_string().ok()?;
                        Some(
                            n.strip_prefix("project-")?
                                .strip_suffix(".llmb")?
                                .to_owned(),
                        )
                    })
                    .collect::<Vec<_>>()))
            }
            "project.save" | "project.snapshot" => {
                let p = if op == "project.save" { path } else { snap };
                persist(&p, &next, false)?;
                return Ok(json!({"path":env::current_dir()?.join(p)}));
            }
            "project.open" => next = read(&path)?,
            "project.restore" => next = read(&snap)?,
            "project.compare" => {
                let prev = read(&snap)?;
                let keys = |v: &V| {
                    v["objects"]
                        .as_object()
                        .map(|o| o.keys().cloned().collect::<Vec<_>>())
                        .unwrap_or_default()
                };
                let mut all = keys(&prev);
                all.extend(keys(&next));
                all.sort();
                all.dedup();
                all.retain(|k| prev["objects"][k] != next["objects"][k]);
                return Ok(json!({"changed":all}));
            }
            "project.undo" => next = self.undo.last().ok_or("nothing to undo")?.clone(),
            "project.redo" => next = self.redo.last().ok_or("nothing to redo")?.clone(),
            "scene.list_objects" => {
                return Ok(json!(next["objects"]
                    .as_object()
                    .unwrap()
                    .keys()
                    .collect::<Vec<_>>()))
            }
            "geometry.vertices" => return self.engine.eval(&next, "vertices", &a),
            "scene.validate" => return self.engine.eval(&next, "check", &a),
            "geometry.inspect" => {
                let stats = self.engine.eval(&next, "check", &a)?;
                return Ok(stats.get(id).ok_or("unknown object")?.clone());
            }
            "material.inspect" => return Ok(next["materials"].take()),
            "sequence.export" => {
                let mut clips = a["clips"].as_array().unwrap().clone();
                if clips.is_empty() || clips.len() > 128 {
                    return Err("expected 1 to 128 clips".into());
                }
                {
                    let jobs = self.jobs.lock().unwrap();
                    for item in &mut clips {
                        let job = jobs
                            .get(item["job"].as_str().ok_or("job id required")?)
                            .ok_or("unknown job")?;
                        if job["state"] != "done" {
                            return Err("job must be finished".into());
                        }
                        item["paths"] = job["paths"].clone();
                    }
                }
                let mut args = a.clone();
                args["clips"] = V::Array(clips);
                return self.engine.eval(&next, "encode", &args);
            }
            "project.export" => {
                let kind = match a["format"].as_str().unwrap_or("obj") {
                    "obj" => "export",
                    "glb" => "glb",
                    "stl" => "stl",
                    _ => return Err("expected obj, glb or stl".into()),
                };
                return self.engine.eval(&next, kind, &a);
            }
            "render.image" => return self.engine.eval(&next, "render", &a),
            "render.submit" => return self.submit(&a),
            "job.verify" => {
                let job = self
                    .jobs
                    .lock()
                    .unwrap()
                    .get(id)
                    .ok_or("unknown job")?
                    .clone();
                if job["state"] != "done" {
                    return Err("job must be complete".into());
                }
                let mut args = a.clone();
                args["paths"] = job["paths"].clone();
                args["frames"] = job["frames"].clone();
                return self.engine.eval(&self.doc, "audit_outputs", &args);
            }
            "job.status" | "job.cancel" => {
                let mut l = self.jobs.lock().unwrap();
                let j = l.get_mut(id).ok_or("unknown job")?;
                if op == "job.cancel" && j["state"] == "running" {
                    j["state"] = json!("cancelled")
                }
                return Ok(j.clone());
            }
            "viewer.open" | "viewer.control" => {
                if self
                    .viewer
                    .as_mut()
                    .and_then(|p| p.try_wait().ok())
                    .flatten()
                    .is_some()
                {
                    self.viewer = None;
                }
                if self.viewer.is_none() {
                    self.viewer = Some(child("app/viewer.exe").spawn()?)
                }
                let pid = self.viewer.as_ref().unwrap().id();
                let mut control = a.clone();
                control["pid"] = json!(pid);
                control["time"] = json!(stamp().to_string());
                persist("data/viewer.json", &control, true)?;
                return Ok(json!({"pid":pid}));
            }
            "viewer.close" => {
                if let Some(mut p) = self.viewer.take() {
                    let _ = p.kill();
                    let _ = p.wait();
                }
                return Ok(json!({"closed":true}));
            }
            "project.batch" | "project.preview" => {
                if a["revision"].as_u64().is_some_and(|r| r != self.revision) {
                    return Err("revision conflict".into());
                }
                for s in a["steps"].as_array().unwrap() {
                    if s.as_object().map(|o| o.len()) != Some(2) {
                        return Err("batch step requires exactly op and args".into());
                    }
                    edit(
                        &mut self.engine,
                        &mut next,
                        s["op"].as_str().ok_or("missing op")?,
                        s["args"].clone(),
                    )?
                }
            }
            _ => edit(&mut self.engine, &mut next, op, a.clone())?,
        }
        let mut audit = json!({});
        if let Some(requests) = a["inspect"].as_array() {
            if requests.len() > 32 {
                return Err("at most 32 inspections per batch".into());
            }
            let mut reports = vec![];
            for q in requests {
                let name = q["op"].as_str().ok_or("invalid inspection")?;
                if !(model::inspection(name) && name != "procedural.catalog"
                    || name.starts_with("measure.") && name != "measure.audit")
                {
                    return Err("expected native read-only inspection".into());
                }
                schema::validate(name, &q["args"])?;
                reports.push(self.engine.eval(&next, name, &q["args"])?);
            }
            audit["inspections"] = json!(reports);
        }
        if op == "project.batch" || op == "project.preview" {
            if a.get("checks").is_some() {
                precision::metres(&a["unit"])?;
                audit["verification"] = self.engine.eval(&next, "measure.verify", &a)?;
            } else if op == "project.batch" && (a.get("unit").is_some() || a.get("frame").is_some())
            {
                return Err("batch unit and frame require checks".into());
            }
        }
        if let Some(lock) = next.get("constraints") {
            audit["constraints"] = self.engine.eval(&next, "measure.verify", lock)?;
        }
        let passed = audit["verification"]["pass"] != false
            && audit["constraints"]["pass"] != false
            && !audit["inspections"]
                .as_array()
                .is_some_and(|r| r.iter().any(|x| x["pass"] == false));
        if op == "project.preview" {
            audit["pass"] = json!(passed);
            audit["revision"] = json!(self.revision);
            let unit = a.get("unit").cloned().unwrap_or(json!("m"));
            audit["scene"] = self.engine.eval(
                &next,
                "measure.scene",
                &json!({"unit":unit,"frame":a["frame"]}),
            )?;
            return Ok(audit);
        }
        if !passed {
            return Err(format!("dimensional check failed, transaction discarded: {audit}").into());
        }
        if !matches!(op, "project.undo" | "project.redo") {
            let history = next["history"].as_array_mut().ok_or("invalid history")?;
            history.push(json!({"op":op,"id":id,"time":stamp().to_string()}));
            if history.len() > 256 {
                history.remove(0);
            }
        }
        if serde_json::to_vec(&next)?.len() > 64000000 {
            return Err("project size limit".into());
        }
        self.engine.eval(&next, "check", &json!({}))?;
        persist("data/backup.llmb", &self.doc, true)?;
        persist(LIVE, &next, true)?;
        let old = std::mem::replace(&mut self.doc, next);
        if op == "project.undo" {
            self.undo.pop();
            self.redo.push(old)
        } else {
            if op == "project.redo" {
                self.redo.pop();
            } else {
                self.redo.clear()
            }
            self.undo.push(old);
            if self.undo.len() > 48 {
                self.undo.remove(0);
            }
        }
        self.revision += 1;
        audit["revision"] = json!(self.revision);
        audit["objects"] = json!(self.doc["objects"].as_object().unwrap().len());
        Ok(audit)
    }
}
