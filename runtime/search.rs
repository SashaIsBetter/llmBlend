use super::*;

// Each candidate is a real project preview, so permissions, dimensional locks
// and verification use exactly the same implementation as the final commit.
pub fn optimize(rt: &mut project::Runtime, op: &str, a: &V) -> ResultT<V> {
    let id = &a["id"];
    let mut attempts = vec![];
    let mut best = f64::INFINITY;
    let mut winner = V::Null;
    let mut candidates = vec![];
    let metric;
    if op == "agent.unwrap" {
        let sig = rt.call("geometry.topology", json!({"id":id,"unit":"m"}))?;
        metric = "max_stretch";
        for angle in [-1, 60, 45, 30, 15, 5, 0] {
            let mut args = json!({"id":id,"name":a["name"],"resolution":a["resolution"],"fingerprint":sig["fingerprint"],"box":angle<0,"angle":angle.max(0)});
            for k in ["seams", "padding", "tile", "density"] {
                if let Some(x) = a.get(k) {
                    args[k] = x.clone();
                }
            }
            let mut qa = json!({"id":id,"name":a["name"],"strict":true,"count":1});
            if let Some(x) = a.get("max_stretch") {
                qa["max_stretch"] = x.clone();
            }
            candidates.push(json!({"steps":[{"op":"uv.atlas","args":args}],"inspect":[{"op":"uv.inspect","args":qa}]}));
        }
    } else {
        metric = "face_count";
        let targets = a["targets"].as_array().ok_or("missing triangle targets")?;
        if targets.is_empty() || targets.len() > 12 {
            return Err("one to twelve triangle targets required".into());
        }
        let unit = &a["unit"];
        let dst = &a["new_id"];
        for t in targets {
            let mut args = json!({"id":id,"new_id":dst,"unit":unit,"target":t});
            for k in ["all_quads", "angle"] {
                if let Some(x) = a.get(k) {
                    args[k] = x.clone();
                }
            }
            let mut qa =
                json!({"id":dst,"unit":unit,"count":1,"min_quad_ratio":a["min_quad_ratio"]});
            if let Some(x) = a.get("max_faces") {
                qa["max_faces"] = x.clone();
            }
            let mut checks = vec![];
            for m in [
                "boundary_edges",
                "nonmanifold_edges",
                "inconsistent_edges",
                "degenerate_faces",
            ] {
                checks.push(json!({"metric":m,"id":dst,"value":0,"tolerance":0}));
            }
            if let Some(extra) = a["checks"].as_array() {
                checks.extend(extra.iter().cloned());
            }
            candidates.push(json!({"unit":unit,"checks":checks,"steps":[{"op":"retopo.create","args":args}],"inspect":[{"op":"poly.inspect","args":qa},{"op":"geometry.deviation","args":{"id":id,"other":dst,"unit":unit,"bounded":true,"tolerance":a["tolerance"]}}]}));
        }
    }
    for mut request in candidates {
        let mut trial = json!({"parameters":request["steps"][0]["args"]});
        match rt.call("project.preview", request.clone()) {
            Ok(report) => {
                let inspection = &report["inspections"][0];
                let score = inspection[metric].as_f64().ok_or("missing metric")?;
                trial[metric] = json!(score);
                trial["pass"] = report["pass"].clone();
                for k in [
                    "charts",
                    "clean",
                    "overlap_pairs",
                    "quad_ratio",
                    "min_density",
                    "max_density",
                ] {
                    if let Some(x) = inspection.get(k) {
                        trial[k] = x.clone();
                    }
                }
                if let Some(dev) = report["inspections"].get(1) {
                    trial["comparison"] = dev.clone();
                }
                if report["verification"]["pass"] == false {
                    trial["verification"] = report["verification"].clone();
                }
                if report["constraints"]["pass"] == false {
                    trial["constraints"] = report["constraints"].clone();
                }
                if report["pass"] == true && score < best {
                    best = score;
                    request["revision"] = report["revision"].clone();
                    winner = request;
                }
            }
            Err(e) => {
                trial["error"] = json!(e.to_string());
                trial["pass"] = json!(false);
            }
        }
        attempts.push(trial);
    }
    Ok(json!({"pass":!winner.is_null(),"minimized":metric,"attempts":attempts,"batch":winner}))
}
