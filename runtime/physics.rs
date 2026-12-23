use super::*;
pub const TOOLS:&[(&str,&str,&str)]=&[
("physics.world","Replace global SI settings. Gravity m/s^2. Fixed steps per frame, fps 1-240. All changes invalidate the bake.","fps:i! substeps:i! gravity:v! velocity_iterations:i position_iterations:i"),
("physics.body","Bind root mesh to Jolt. motion static or dynamic. shape box, sphere or hull. Box/sphere derived from scaled bounds. mass kg required for dynamic. Velocity m/s, angular rad/s. Replaces prior body.","id:s! motion:s! shape:s! mass:n velocity:v angular:v friction:n restitution:n damping:n angular_damping:n ccd:b sleep:b gravity_factor:n"),
("physics.spring","Named distance constraint between two body centers. length m, frequency Hz (zero is rigid), damping ratio, optional break_force N.","id:s! first:s! second:s! length:n! frequency:n damping:n break_force:n"),
("physics.impulse","Named one-time impulse N s at start of frame interval. Optional world point m.","id:s! body:s! frame:i! impulse:v! point:v"),
("gas.create","Visual smoke and fire grid in SI. counts [nx,ny,nz], cell width m, min and emitter source world m, radius m. Dimensionless smoke, heat and fuel source rates per second. stop inclusive. CPU or OpenCL gpu, auto fallback. verify compares full grid every frame. Read x-fastest cells with simulation.inspect.","id:s! counts:v! min:v! cell:n! source:v! radius:n! fuel:n burn:n heat:n smoke:n wind:v buoyancy:n cooling:n dissipation:n swirl:n turbulence:n stop:i absorption:n brightness:n backend:s verify:b tolerance:n"),
("fluid.create","3D position-based liquid in SI. Regular seed lattice from origin. counts [nx,ny,nz], spacing m, min and max bounds, colliders lists Jolt sphere or box IDs for two-way impulses, optional AABB obstacles [{min,max}]. Density kg/m3, viscosity is XSPH blend. mode liquid or particles. Liquid pressure backend cpu, gpu or auto. Verify each correction against CPU using tolerance in metres. Optional surface_cell enables animated isosurfaces, surface_radius adjusts reconstruction in metres.","id:s! origin:v! counts:v! spacing:n! min:v! max:v! density:n viscosity:n iterations:i velocity:v obstacles:a colliders:a backend:s verify:b tolerance:n color:s radius:n mode:s surface_cell:n surface_radius:n transmission:n ior:n restitution:n acceleration:v"),
("physics.network","XPBD cloth, rope or spring lattice. World points m. edges [[a,b],...] or grid columns for cloth. Optional pinned indices, triangles and floor height. Compliance m/N.","id:s! points:a! edges:a columns:i triangles:a pins:a mass:n compliance:n iterations:i damping:n velocity:v floor:n radius:n color:s acceleration:v"),
("simulation.remove","Remove an entry and clear cached dynamics. Group bodies, springs, impulses or fields.","group:s! id:s!"),
("simulation.clear","Clear cached playback, optionally reset all simulation definitions.","reset:b"),
("agent.simulate","Preview up to eight substep counts against simulation.verify checks. Returns least substeps passing and a revision and checksum guarded batch. No active edits.","start:i! end:i! substeps:a! checks:a!"),
("simulation.bake","Bake frame range inclusively with fixed substeps. start is initial state. Cache, diagnostics and configuration persist in project. Optional expected_sha256 guards exact baked frames.","start:i! end:i! expected_sha256:s timeout_seconds:i"),
("simulation.inspect","Read SI definitions, cache identity, timing, per-frame body states, contact witnesses, field diagnostics and spring forces. Optional body or field id and particle page.","frame:i id:s start:i count:i"),
("simulation.verify","Check all frames in range against explicit absolute tolerances. Each check {metric,value,tolerance,comparison?,id?,frame?}. comparison equal, min or max. Body position.z, velocity.x, speed, field mass, max_speed, max_compression, escaped, max_strain, pin_error or global max_penetration, contacts, kinetic, potential. Coupled scenes also report combined_momentum.x, combined_kinetic and exchanges. Gas fields support smoke, smoke_z, heat, fuel, peak_heat and cpu_max_error.","checks:a! start:i end:i"),
("fluid.surface","Extract liquid at a baked frame as a separate editable mesh in world metres. cell is level-set spacing, radius is reconstruction support.","id:s! frame:i! new_id:s! cell:n! radius:n material:s"),
("render.device","Probe gpu (OpenCL), dxr (Windows) or metal (Mac). require_hardware rejects devices without dedicated ray tracing.","backend:s require_hardware:b")
];
pub fn edit(doc: &mut V, op: &str, mut a: V) -> ResultT<()> {
    if doc.get("dynamics").is_none() {
        doc["dynamics"] = json!({});
    }
    let sim = &mut doc["dynamics"];
    sim.as_object_mut().ok_or("bad simulation")?.remove("cache");
    match op {
        "simulation.clear" => {
            if a["reset"] == true {
                *sim = json!({})
            }
        }
        "physics.world" => sim["world"] = a,
        "simulation.remove" => {
            let g = a["group"].as_str().unwrap();
            if !matches!(g, "bodies" | "springs" | "impulses" | "fields") {
                return Err("invalid group".into());
            }
            sim[g]
                .as_object_mut()
                .ok_or("missing group")?
                .remove(a["id"].as_str().unwrap())
                .ok_or("unknown entry")?;
        }
        _ => {
            let group = match op {
                "physics.body" => "bodies",
                "physics.spring" => "springs",
                "physics.impulse" => "impulses",
                "gas.create" | "fluid.create" | "physics.network" => "fields",
                _ => return Err("unknown simulation tool".into()),
            };
            let id = a.as_object_mut().unwrap().remove("id").unwrap();
            if group == "fields" {
                a["solver"] = json!(if op == "gas.create" {
                    "gas"
                } else if op == "fluid.create" {
                    "pbf"
                } else {
                    "xpbd"
                });
            }
            sim[group][id.as_str().unwrap()] = a;
        }
    }
    Ok(())
}

pub fn search(rt: &mut project::Runtime, a: &V) -> ResultT<V> {
    let options = a["substeps"].as_array().ok_or("substeps array")?;
    if options.is_empty() || options.len() > 8 {
        return Err("choose 1 to 8 candidate counts".into());
    }
    let mut world = rt.call("simulation.inspect", json!({}))?["configuration"]["world"].clone();
    if world.is_null() {
        world = json!({"gravity":[0,0,-9.80665],"fps":24});
    }
    let mut attempts = vec![];
    let mut winner = V::Null;
    let mut best = 129;
    for opt in options {
        let n = opt
            .as_u64()
            .filter(|v| (1..=128).contains(v))
            .ok_or("substeps must be integers 1-128")?;
        world["substeps"] = opt.clone();
        let mut request = json!({"steps":[{"op":"physics.world","args":world},
            {"op":"simulation.bake","args":{"start":a["start"],"end":a["end"]}}],
            "inspect":[{"op":"simulation.verify","args":{"checks":a["checks"]}}]});
        match rt.call("project.preview", request.clone()) {
            Ok(result) => {
                let report = &result["inspections"][0];
                attempts.push(json!({"substeps":n,"pass":result["pass"],"verification":report,"constraints":result["constraints"]}));
                if result["pass"] == true && n < best {
                    best = n;
                    request["revision"] = result["revision"].clone();
                    request["steps"][1]["args"]["expected_sha256"] = report["sha256"].clone();
                    winner = request;
                }
            }
            Err(e) => attempts.push(json!({"substeps":n,"pass":false,"error":e.to_string()})),
        }
    }
    Ok(json!({"pass":!winner.is_null(),"minimized":"substeps","attempts":attempts,"batch":winner}))
}
