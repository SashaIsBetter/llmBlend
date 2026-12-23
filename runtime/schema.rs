use super::*;
const XYZ: &str = "position:v rotation:v scale:v";
const MODEL:&str="id:s! kind:s size:v radius:n height:n tube:n top:n segments:i profile:a points:a divisions:i twist:n vertices:a faces:a source:s parent:s material:s hidden:b modifiers:a keys:a interpolation:s gravity:n velocity:n floor:n bones:a weights:a plane:s";
const IMAGE: &str = "width:i height:i samples:i bounces:i frame:n exposure:n pass:s smooth_angle:n denoise:n backend:s require_hardware:b verify:b max_rmse:n max_error:n seed:i timeout_seconds:i";
pub fn catalog() -> Vec<V> {
    let mut list = vec![];
    let mut add = |name: &str, description: &str, fields: &str| {
        let mut props = json!({});
        let mut required = vec![];
        for field in fields.split_whitespace() {
            let (key, t) = field.split_once(':').unwrap();
            if t.ends_with('!') {
                required.push(key)
            }
            props[key] = match t.as_bytes()[0] {
                b'v' => json!({"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3}),
                b'a' => json!({"type":"array"}),
                b'b' => json!({"type":"boolean"}),
                b'i' => json!({"type":"integer"}),
                b'n' => json!({"type":"number"}),
                b'o' => json!({"type":"object"}),
                _ => json!({"type":"string"}),
            };
        }
        list.push(json!({"name":name,"description":description,"inputSchema":{"type":"object","properties":props,"required":required,"additionalProperties":false}}));
    };
    add(
        "project.create",
        "Start a new editable scene. Undo restores previous state.",
        "name:s!",
    );
    add(
        "project.inspect",
        "Return scene and editable settings, excluding mesh buffers.",
        "",
    );
    add(
        "project.history",
        "List reversible edits and redo count.",
        "",
    );
    add(
        "project.save",
        "Save a new named .llmb under data without overwriting.",
        "name:s!",
    );
    add(
        "project.open",
        "Restore a saved project by stem.",
        "name:s!",
    );
    add("project.list", "List saved projects.", "");
    add("project.snapshot", "Create a named checkpoint.", "name:s!");
    add("project.restore", "Restore a named checkpoint.", "name:s!");
    add(
        "project.compare",
        "Compare current objects to a checkpoint.",
        "name:s!",
    );
    add("project.undo", "Reverse the last edit.", "");
    add("project.redo", "Replay the last undone edit.", "");
    add("project.batch","Commit an atomic array of {op,args} scene edits. Optional revision guards against stale edits.","steps:a! revision:i checks:a unit:s frame:n inspect:a");
    add(
        "project.export",
        "Export visible posed geometry. format obj (metres), stl (binary mm) or glb (Y up metres, static with atlas and base color texture). resolution overrides GLB tile pixels.",
        "frame:n format:s resolution:i ids:a",
    );
    add("scene.list_objects", "List stable object identifiers.", "");
    add(
        "scene.validate",
        "Evaluate all solids and return topology, area and volume.",
        "frame:n",
    );
    add("geometry.create_mesh","Create box, sphere, cylinder, torus, lathe, extrude or mesh. Z up, degrees. Mesh needs vertices and outward triangles. Use source for an instance.",&format!("{MODEL} {XYZ}"));
    add(
        "scene.modify",
        "Update object fields, including ordered modifiers or animation keys.",
        &format!("{MODEL} {XYZ}"),
    );
    add(
        "scene.delete_object",
        "Remove an unreferenced object.",
        "id:s!",
    );
    add(
        "scene.duplicate_object",
        "Copy an editable object.",
        "id:s! new_id:s!",
    );
    add(
        "geometry.inspect",
        "Inspect local geometry statistics.",
        "id:s!",
    );
    add(
        "geometry.extrude",
        "Extrude a counterclockwise XY profile into a new centered solid.",
        "id:s! profile:a! height:n! twist:n divisions:i material:s position:v",
    );
    add(
        "geometry.bevel",
        "Inset convex faces for a chamfer.",
        "id:s! width:n!",
    );
    add("geometry.boolean","Combine with a tool in local coordinates. Use difference, union or intersection. Hide tool separately.","id:s! tool:s! mode:s!");
    add(
        "geometry.subdivide",
        "Refine triangles by factor 2 to 8, optionally smooth.",
        "id:s! factor:i smooth:b",
    );
    add(
        "geometry.array",
        "Union repeated copies.",
        "id:s! count:i! offset:v!",
    );
    add(
        "geometry.mirror",
        "Reflect about a plane normal.",
        "id:s! axis:v!",
    );
    add(
        "geometry.decimate",
        "Simplify within spatial tolerance.",
        "id:s! tolerance:n!",
    );
    add(
        "sculpt.apply_brush",
        "Local grab, inflate, pinch or flatten with quadratic falloff.",
        "id:s! mode:s! center:v! radius:n! strength:n delta:v",
    );
    add(
        "material.create",
        "Create a metallic roughness material. Hex color and optional checker or bands texture.",
        "id:s! color:s! metallic:n roughness:n emission:n texture:s transmission:n ior:n",
    );
    add(
        "material.modify",
        "Update material parameters.",
        "id:s! color:s metallic:n roughness:n emission:n texture:s transmission:n ior:n",
    );
    add("material.inspect", "List materials.", "");
    add(
        "animation.add_keyframe",
        "Insert transform keys at a frame.",
        &format!("id:s! frame:n! {XYZ}"),
    );
    add(
        "simulation.configure",
        "Set gravity, initial vertical velocity and floor clamp at 24 fps.",
        "id:s! gravity:n! velocity:n floor:n",
    );
    add(
        "render.set_camera",
        "Set perspective camera, vertical FOV degrees, optional aperture radius and focus distance in metres, or offline ortho_width in metres.",
        "eye:v! target:v! fov:n aperture:n focus_distance:n ortho_width:n",
    );
    add(
        "light.set",
        "Set directional studio key light.",
        "direction:v! power:n",
    );
    add(
        "render.image",
        "Render PNG. Pass beauty, depth, normal, albedo, metallic, roughness, emission or mask. Returns path and MCP image.",
        IMAGE,
    );
    add(
        "render.submit",
        "Queue an isolated still or inclusive frame range.",
        &format!("{IMAGE} start:i end:i"),
    );
    add(
        "job.status",
        "Get progress, paths, per-frame backend, hardware and numeric verification evidence.",
        "id:s!",
    );
    add("job.verify","Decode saved PNGs from a completed job and check dimensions, pixel SHA-256 and recorded CPU comparison evidence. Error thresholds require verified renders.","id:s! backend:s require_hardware:b require_verified:b max_rmse:n max_error:n");
    add("studio.status","Report runtime platform, package metadata, update policy, last update check and session blockers.","");
    add("studio.auto_update","Enable or pause checks on the next packaged Studio launch. Never switches repository or restarts active work.","enabled:b!");
    add(
        "job.cancel",
        "Stop a queued job or cancel between frames.",
        "id:s!",
    );
    add(
        "viewer.open",
        "Open native viewer attached to active scene.",
        "",
    );
    add("viewer.close", "Close the managed viewer.", "");
    add("rig.bind","Attach FK bones. Each bone has head, tail, optional earlier parent index, XYZ rotation or keys [{frame,rotation}]. Optional normalized weight matrix by evaluated vertex and bone. Omit for automatic weights.","id:s! bones:a! weights:a");
    add(
        "uv.unwrap",
        "Generate normalized planar UVs using xy, xz or yz. Included in OBJ.",
        "id:s! plane:s!",
    );
    add(
        "geometry.vertices",
        "Read evaluated vertex positions, UVs and skin weights by index, up to 2048 at once.",
        "id:s! frame:n start:i count:i",
    );
    add(
        "geometry.create_curve",
        "Create a round tube along a list of 3D points, segments up to 64.",
        "id:s! points:a! radius:n! segments:i material:s",
    );
    add(
        "geometry.edit_vertices",
        "Append local edits [{index,position}] on the evaluated unposed mesh.",
        "id:s! edits:a!",
    );
    add(
        "sculpt.smooth",
        "Apply one Laplacian smoothing pass with radial falloff.",
        "id:s! center:v radius:n strength:n",
    );
    add(
        "viewer.control",
        "Open or update viewer. Send desired state together, including frame 0-120.",
        "frame:i selected:s wire:b playing:b reset_camera:b focus:b",
    );
    add("precision.create","Create box by size or cylinder/sphere by diameter with explicit chord_error (max radial mesh error). Lengths incl. local position use unit. Rotation XYZ degrees. Cite source with reference.","id:s! kind:s! unit:s! size:v diameter:n height:n chord_error:n position:v rotation:v reference:s material:s parent:s hidden:b");
    add("precision.fit","Set scale to match positive target [x,y,z] lengths along object axes before rotation and parenting. Uses evaluated local mesh.","id:s! unit:s! size:v!");
    add("precision.align","Place anchor on other_anchor plus world offset. Axes subset xyz. Anchors center, origin, vertex:N or -0+ per XYZ, e.g. 00- bottom and 00+ top.","id:s! other:s! unit:s! anchor:s! other_anchor:s! offset:v axes:s");
    add("measure.object","Evaluated world min/max/size/center, local_size, origin, surface area and volume. Optional projection direction. Length, area and volume use unit, unit squared and unit cubed.","id:s! unit:s! direction:v frame:n");
    add("measure.scene","World bounds and individual measurements for visible objects, or explicit ids including hidden cutters.","unit:s! ids:a include_hidden:b frame:n");
    add("measure.pair","World vector from anchor to other_anchor and distance. Optional surfaces (default true) measures solid gap and intersection volume. Use surfaces=false for two vertices on one mesh.","id:s! other:s! unit:s! anchor:s other_anchor:s surfaces:b frame:n");
    add("measure.verify","Compare evaluated geometry with explicit requirements. Returns pass, actual and signed error for each check.","unit:s! checks:a! frame:n");
    add("precision.lock","Replace saved dimensional checks at one frame. Any edit violating them is rejected. Inspect existing constraints before replacing.","unit:s! checks:a! frame:n");
    add(
        "precision.unlock",
        "Explicitly remove saved dimensional checks from the active project.",
        "",
    );
    add("project.preview","Evaluate batch edits and optional tolerance checks without persistence. Use returned revision with project.batch.","steps:a! revision:i checks:a unit:s frame:n inspect:a");
    add("reference.calibrate","Estimate length and interval from a known length in a verified equal-scale reference. pixel_error is absolute uncertainty per measured span. Refuses uncalibrated scale.","unit:s! reference_length:n! length_error:n! reference_pixels:n! target_pixels:n! pixel_error:n! same_scale:b!");
    add("measure.section","Slice a solid at world coordinate at along axis x, y or z. Returns cross-section area, bounds, hole count and contours with perimeters.","id:s! unit:s! axis:s! at:n! frame:n");
    add("measure.probe","Trace a world segment through one mesh. Returns crossing coordinates, face normals and thicknesses for complete entry/exit spans. Start and end outside the solid away from tangent edges.","id:s! unit:s! start:v! end:v! frame:n");
    add("precision.frame","Frame evaluated geometry at frame zero using a bounding sphere, optional id, eye direction from target, vertical fov, width/height aspect and margin factor.","id:s direction:v fov:n aspect:n margin:n");
    add("measure.interference","Scan 2–128 meshes (default visible) for intersection or gaps below clearance. Returns violating pairs. At zero clearance, touching is allowed.","unit:s! clearance:n! ids:a frame:n");
    add("measure.audit","Report recorded source labels, objects lacking references, and status of saved dimensional checks. Does not certify source accuracy.","");
    for &(name, description, fields) in model::TOOLS.iter().chain(physics::TOOLS.iter()) {
        add(name, description, fields)
    }
    add("sequence.export","Encode silent H.264 MP4 from completed render jobs. Each clip uses job id, optional zero-based inclusive first,last, reverse, repeat and transition crossfade frames. Output is decoded to check frame count.","clips:a! fps:i bitrate:i");
    add("agent.unwrap","Try box and six planar chart thresholds, reject defects and minimize maximum stretch. Read-only. Submit returned batch to project.batch to apply.","id:s! name:s! resolution:i! seams:a padding:n tile:i density:n max_stretch:n");
    add("agent.retopology","Evaluate up to 12 triangle targets, reject failed topology, dimensional, quad and bounded distance checks, minimize polygon count. Read-only. Submit returned batch to project.batch to apply.","id:s! new_id:s! unit:s! targets:a! tolerance:n! min_quad_ratio:n! max_faces:i angle:n all_quads:b checks:a");
    add("poly.import_obj","Import inline OBJ geometry as a single closed editable polygon cage, ignoring shading and groups. Negative indices supported. unit specifies input scale.","id:s! unit:s! text:s! material:s");
    drop(add);
    for item in list.iter_mut() {
        let sim = item["name"] == "simulation.verify";
        let comp = item["name"] == "composite.set";
        let props = &mut item["inputSchema"]["properties"];
        let vector = json!({"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3});
        let stroke = json!({"type":"object","required":["mode","path","radius","strength"],"additionalProperties":false,"properties":{
        "mode":{"type":"string","enum":["draw","clay","clay_strips","crease","smooth","flatten","scrape","inflate","pinch","grab","snake_hook","elastic","blob","pose","layer","mask","detail"]},
        "path":{"type":"array","items":vector,"minItems":1},"pressure":{"type":"array","items":{"type":"number","minimum":0,"maximum":1}},
        "radius":{"type":"number"},"spacing":{"type":"number"},"strength":{"type":"number"},"delta":vector,"direction":vector,"angle":{"type":"number"},"symmetry":{"type":"string"},"front_only":{"type":"boolean"},
        "falloff":{"type":"string","enum":["smooth","sharp","linear","constant","sphere"]},"alpha":{"type":"array","items":{"type":"number"}},"vertices":{"type":"array","items":{"type":"integer"}},"faces":{"type":"array","items":{"type":"integer"}},"mask_mode":{"type":"string","enum":["add","subtract","replace"]},"seed":{"type":"integer"},"texture_scale":{"type":"number"}}});
        if props.get("clips").is_some() {
            props["clips"]["items"] = json!({"type":"object","required":["job"],"additionalProperties":false,"properties":{"job":{"type":"string"},"first":{"type":"integer"},"last":{"type":"integer"},"repeat":{"type":"integer"},"transition":{"type":"integer"},"reverse":{"type":"boolean"}}});
        }
        if props.get("marks").is_some() {
            props["marks"]["items"] = json!({"type":"object","required":["path","radius"],"additionalProperties":false,"properties":{"path":{"type":"array","items":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"number"}}},"color":{"type":"string"},"radius":{"type":"number"},"hardness":{"type":"number"},"opacity":{"type":"number"},"erase":{"type":"boolean"}}});
        }
        if props.get("outputs").is_some() {
            props["nodes"]["additionalProperties"] = json!({"type":"object","required":["type"],"additionalProperties":false,"properties":{"type":{"type":"string","enum":["value","position","normal","uv","add","multiply","subtract","mix","noise","checker","sin","clamp","dot","length","x","y","z","power"]},"a":{"type":"string"},"b":{"type":"string"},"factor":{"type":"string"},"value":{}}});
        }
        if props.get("lights").is_some() {
            props["lights"]["items"] = json!({"type":"object","required":["type","power"],"additionalProperties":false,"properties":{"type":{"type":"string","enum":["sun","point","spot","area"]},"position":vector,"direction":vector,"angle":{"type":"number"},"radius":{"type":"number"},"power":{"type":"number"},"color":{"type":"string"}}});
        }
        if props.get("strokes").is_some() {
            props["strokes"]["items"] = stroke.clone()
        }
        if props.get("stroke").is_some() {
            props["stroke"] = stroke
        }
        if !comp && props.get("nodes").is_some() && props.get("outputs").is_none() {
            props["nodes"]["additionalProperties"] = json!({"type":"object","required":["type"],"additionalProperties":false,"properties":{"type":{"type":"string"},"input":{"type":"string"},"tool":{"type":"string"},"args":{"type":"object"}}});
        }
        if props.get("parameters").is_some() {
            props["parameters"]["additionalProperties"] = json!({"type":"number"});
        }
        if props.get("inspect").is_some() {
            props["inspect"]["items"] = json!({"type":"object","required":["op","args"],"properties":{"op":{"type":"string"},"args":{"type":"object"}}});
        }
        if props.get("unit").is_some() {
            props["unit"]["enum"] = json!(["um", "mm", "cm", "m", "in", "ft"]);
        }
        if props.get("ids").is_some() {
            props["ids"]["items"] = json!({"type":"string"});
        }
        if props.get("steps").is_some() {
            props["steps"]["items"] = json!({"type":"object","required":["op","args"],"properties":{"op":{"type":"string"},"args":{"type":"object"}},"additionalProperties":false});
        }
        if sim {
            props["checks"]["items"] = json!({"type":"object","required":["metric","value","tolerance"],"additionalProperties":false,"properties":{"metric":{"type":"string"},"frame":{"type":"integer"},"id":{"type":"string"},"comparison":{"type":"string","enum":["equal","min","max"]},"value":{"type":"number"},"tolerance":{"type":"number","minimum":0}}});
        } else if props.get("checks").is_some() {
            props["checks"] = json!({"type":"array","minItems":1,"maxItems":256,
            "items":{"type":"object","required":["id","metric","value","tolerance"],"additionalProperties":false,"properties":{
             "id":{"type":"string"},"other":{"type":"string"},"anchor":{"type":"string"},"other_anchor":{"type":"string"},
             "axis":{"type":"string","enum":["x","y","z"]},"at":{"type":"number"},
             "metric":{"type":"string","description":"holes, section_area and bore_size.x/y/z require axis and at. Other metrics: size.x, local_size.y, min.z, max.x, center.y, origin.z, delta.x etc. or distance, gap, area, volume, overlap_volume. Pair metrics require other. Topology metrics: triangles, vertices, components, genus, degenerate_faces, boundary_edges, nonmanifold_edges, inconsistent_edges, min_edge, max_edge, max_aspect, min_face_area."},
             "value":{"type":"number"},"tolerance":{"type":"number","minimum":0},"comparison":{"type":"string","enum":["equal","min","max"]}
            }}});
        }
    }
    list
}
pub fn validate(op: &str, a: &V) -> ResultT<()> {
    validate_fields(op, a, false)
}
pub fn validate_fields(op: &str, a: &V, partial: bool) -> ResultT<()> {
    static TOOLS: std::sync::OnceLock<Vec<V>> = std::sync::OnceLock::new();
    if op == "runtime.stop" && a == &json!({}) {
        return Ok(());
    }
    let tool = TOOLS
        .get_or_init(catalog)
        .iter()
        .find(|v| v["name"] == op)
        .ok_or("unknown operation")?;
    let schema = &tool["inputSchema"];
    for key in schema["required"].as_array().unwrap() {
        if !partial && a.get(key.as_str().unwrap()).is_none() {
            return Err(format!("missing {key}").into());
        }
    }
    if let Some(u) = a.get("unit") {
        precision::metres(u)?;
    }
    if let Some(x) = a.get("revision") {
        if !x.is_u64() {
            return Err("invalid revision".into());
        }
    }
    for (k, v) in a.as_object().ok_or("expected object")? {
        let spec = &schema["properties"][k];
        let ok = match spec["type"].as_str() {
            Some("object") => v.is_object(),
            Some("integer") => v.is_i64(),
            Some("number") => v.is_number(),
            Some("string") => v.is_string(),
            Some("boolean") => v.is_boolean(),
            Some("array") => v.as_array().is_some_and(|l| {
                spec["minItems"] != 3 || l.len() == 3 && l.iter().all(V::is_number)
            }),
            _ => false,
        };
        if !ok {
            return Err(format!("invalid parameter {k}").into());
        }
        if ["id", "name", "new_id"].contains(&k.as_str()) {
            let s = v.as_str().unwrap();
            if s.is_empty()
                || s.len() > 80
                || !s
                    .chars()
                    .all(|c| c.is_ascii_alphanumeric() || " -_".contains(c))
            {
                return Err("use letters, digits, spaces, - or _".into());
            }
        }
    }
    Ok(())
}
