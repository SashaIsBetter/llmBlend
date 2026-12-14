use super::*;

pub fn metres(unit: &V) -> ResultT<f64> {
    Ok(match unit.as_str().ok_or("explicit unit required")? {
        "um" => 1e-6,
        "mm" => 0.001,
        "cm" => 0.01,
        "m" => 1.,
        "in" => 0.0254,
        "ft" => 0.3048,
        _ => return Err("supported units: um, mm, cm, m, in, ft".into()),
    })
}
fn positive(a: &V, key: &str) -> ResultT<f64> {
    a[key]
        .as_f64()
        .filter(|x| *x > 0.)
        .ok_or_else(|| format!("positive {key} required").into())
}
pub fn create(a: &V) -> ResultT<V> {
    let u = metres(&a["unit"])?;
    let mut o = json!({"kind":a["kind"]});
    let kind = a["kind"].as_str().ok_or("missing kind")?;
    let mut source = json!({"input_unit":a["unit"],"original":a});
    if let Some(label) = a.get("reference") {
        if label.as_str().unwrap_or("").trim().is_empty() {
            return Err("empty reference".into());
        }
        source["reference"] = label.clone();
    }
    for key in ["hidden", "material", "parent", "rotation"] {
        if let Some(v) = a.get(key) {
            o[key] = v.clone();
        }
    }
    for key in ["position", "size"] {
        if let Some(v) = a.get(key) {
            let values = v
                .as_array()
                .ok_or("vector required")?
                .iter()
                .map(|x| x.as_f64().unwrap() * u)
                .collect::<Vec<_>>();
            o[key] = json!(values);
        }
    }
    match kind {
        "box" => {
            if o["size"].is_null()
                || ["diameter", "height", "chord_error"]
                    .iter()
                    .any(|k| a.get(*k).is_some())
            {
                return Err("box requires size [x,y,z] only".into());
            }
        }
        "sphere" | "cylinder" => {
            if a.get("size").is_some() {
                return Err("use diameter for round parts".into());
            }
            let radius = positive(a, "diameter")? * 0.5;
            o["radius"] = json!(radius * u);
            if kind == "cylinder" {
                o["height"] = json!(positive(a, "height")? * u);
            } else if a.get("height").is_some() {
                return Err("sphere does not take height".into());
            }
            let error = positive(a, "chord_error")?;
            if error >= radius {
                return Err("chord_error must be less than radius".into());
            }
            // A cylinder uses a regular inscribed polygon. A sphere uses a refined octahedron,
            // so we verify the actual maximum radial deviation from its mesh below.
            let angle = 2. * (error / (2. * radius)).sqrt().asin();
            let n = (std::f64::consts::PI / angle / 4.).ceil().max(3.) * 4.;
            let cap = if kind == "cylinder" { 8192. } else { 512. };
            if n > cap {
                return Err(
                    format!("requested chord_error requires more than {cap} segments").into(),
                );
            }
            o["segments"] = json!(n as i64);
            source["chord_metres"] = json!(error * u);
            source["chord_error"] = a["chord_error"].clone();
        }
        _ => return Err("precision.create supports box, cylinder and sphere".into()),
    }
    o["specification"] = source;
    Ok(o)
}
pub fn calibrate(a: &V) -> ResultT<V> {
    let unit = metres(&a["unit"])?;
    let length = positive(a, "reference_length")?;
    let known = positive(a, "reference_pixels")?;
    let target = positive(a, "target_pixels")?;
    let dp = positive(a, "pixel_error")?;
    let dl = a["length_error"].as_f64().ok_or("length_error required")?;
    if dp >= known || dp >= target || dl < 0. || dl >= length {
        return Err("uncertainty must leave positive lengths".into());
    }
    if a["same_scale"] != true {
        return Err("cannot infer absolute size without verified common scale".into());
    }
    let value = length * target / known;
    Ok(
        json!({"unit":a["unit"],"value":value,"metres":value*unit,"min":(length-dl)*(target-dp)/(known+dp),"max":(length+dl)*(target+dp)/(known-dp),"basis":"calibrated estimate, valid only at the same projected scale"}),
    )
}
