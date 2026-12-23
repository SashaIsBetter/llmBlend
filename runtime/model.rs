use super::*;
pub const TOOLS:&[(&str,&str,&str)]=&[
 ("uv.project","Project local XYZ points onto evaluated triangles and interpolate UV by barycentric weights. Optional tolerance gates maximum distance.","id:s! unit:s! points:a! name:s tolerance:n"),
 ("uv.paint","Append editable brush marks in absolute UVs. Each mark has path [[u,v],...], radius in pixels, color #RRGGBB, optional opacity, hardness and erase. reset clears previous marks. Bind with uv.inspect fingerprint.","id:s! name:s! fingerprint:s! marks:a! reset:b"),
 ("material.graph","Set graph on existing material. nodes map to {type,a?,b?,factor?,value?}. Link by node name. outputs map color, roughness, metallic or emission to node names. Empty nodes and outputs clear graph.","id:s! nodes:o! outputs:o!"),
 ("material.sample","Evaluate shader nodes at points [{position,normal,uv}] in local metres. Returns node values and surface properties.","id:s! points:a!"),
 ("light.rig","Replace additional lights. lights array of {type:point|sun|spot|area,color,power,position,direction,radius,angle}. Positions and radii in metres, direction points toward scene.","lights:a!"),
 ("rig.solve","Key CCD inverse kinematics for a bone tail. Local target in unit. Reject residual over tolerance.","id:s! unit:s! tip:i! target:v! frame:n! tolerance:n! root:i iterations:i"),
 ("rig.inspect","Pose endpoints and maximum weight normalization error. Optional tip target and tolerance gate.","id:s! unit:s! frame:n world:b tip:i target:v tolerance:n"),
 ("rig.retarget","Transfer rotation tracks between compatible rigs via [[sourceBone,destinationBone],...].","id:s! source:s! pairs:a!"),
 ("animation.track","Replace transform keys, interpolation linear, step, smooth or cubic, and optional period in frames.","id:s! keys:a! interpolation:s period:n"),
 ("animation.sample","Measure world origins and bounds at requested frames and gate maximum sampled origin step.","id:s! frames:a! unit:s! max_step:n"),
 ("composite.set","Beauty postprocess DAG of {type,input,...}. Use empty nodes and output beauty to reset.","nodes:o! output:s!"),
 ("drawing.set","Replace normalized vector layers [{color,width,points,fill,start,end,offset,velocity,opacity}]. Width relative to height.","layers:a!"),
 ("render.audit","In-memory image verification. Pixel probes [[x,y]], SHA256, luminance and clipping. Up to 1024 square and 16 samples.","width:i height:i samples:i bounces:i pass:s frame:n exposure:n smooth_angle:n denoise:n backend:s require_hardware:b verify:b max_rmse:n max_error:n seed:i timeout_seconds:i probes:a min_mean:n max_mean:n min_contrast:n expected_hash:s"),
 ("poly.create","Create outward closed cage from XYZ vertices and polygon index arrays. Local coordinates.","id:s! unit:s! vertices:a! faces:a! material:s"),
 ("poly.inspect","Page stable cage vertices and polygon loops. Optional level overrides active level. Gate with min_quad_ratio or max_faces.","id:s! unit:s! start:i count:i level:i min_quad_ratio:n max_faces:i"),
 ("poly.loop","Trace opposite edges through quad strips from [a,b].","id:s! edge:a!"),
 ("poly.edit","Base cage edit. mode move (moves [{index,position}], optional mirror x/y/z and matching tolerance), bridge (face, other_face and optional twist), loop_cut (edge and fraction), split (face and diagonal edge), dissolve or collapse (edge), triangulate, extrude or inset (face, distance, inset), replace (vertices and faces). Use poly.inspect fingerprint.","id:s! unit:s! fingerprint:s! mode:s! moves:a mirror:s tolerance:n edge:a fraction:n face:i other_face:i twist:i distance:n inset:n vertices:a faces:a"),
 ("retopo.create","Extract evaluated local mesh to new cage, optional simplification tolerance or triangle target, pair triangles by normal angle and convexity. all_quads applies linear subdivision if triangles remain. Inspect actual counts.","id:s! new_id:s! unit:s! tolerance:n target:i angle:n all_quads:b"),
 ("retopo.relax","Tangential smoothing and closest point projection to reference in same local coordinates. Optional pins, strength and snap [0,1].","id:s! tool:s! fingerprint:s! iterations:i strength:n snap:n pins:a"),
 ("multires.configure","Set active level 0..7 and scheme catmull or linear. Lower levels retain fine details. Changing scheme requires empty layers.","id:s! level:i! scheme:s"),
 ("multires.sculpt","Capture indexed displacement layer at active level using local sculpt strokes. Use poly.inspect fingerprint for that level.","id:s! fingerprint:s! name:s! unit:s! strokes:a! symmetry:s max_displacement:n"),
 ("multires.smooth","Parallel weighted Laplacian brush. backend gpu (OpenCL doubles), cpu or auto. verify compares GPU against CPU, tolerance in unit.","id:s! fingerprint:s! name:s! unit:s! center:v! radius:n! strength:n! iterations:i backend:s verify:b tolerance:n max_displacement:n"),
 ("multires.layer","Set opacity or remove a detail layer by name.","id:s! name:s! opacity:n remove:b"),
 ("multires.inspect","List saved displacement layers and active subdivision levels. Optional name pages [index,dx,dy,dz] in requested units.","id:s! unit:s! name:s start:i count:i"),
 ("uv.atlas","Create or regenerate a named corner UV set on evaluated triangles. Seams are vertex pairs from geometry.edges. angle limits planar charts. box uses dominant-axis charts. padding in pixels, tile starts at 1001.","id:s! name:s! fingerprint:s! seams:a angle:n box:b resolution:i padding:n tile:i density:n"),
 ("uv.edit","Edit named UV corners with changes [{face,corner,uv:[u,v]}] or transform chart via chart, scale, angle, offset. Use uv.inspect fingerprint.","id:s! name:s! fingerprint:s! changes:a chart:i scale:n angle:n offset:a"),
 ("uv.pack","Repack charts to UDIM tile. Optional density in pixels per local metre.","id:s! name:s! fingerprint:s! resolution:i padding:n tile:i density:n"),
 ("uv.select","Activate or remove a named set. Active set exports per corner through OBJ.","id:s! name:s! remove:b"),
 ("uv.inspect","Inspect named or active set, page triangle corners, chart IDs, overlap witnesses and stretch. strict gates flipped, degenerate, overlapping or out-of-tile faces. Optional limits gate too.","id:s! name:s start:i count:i strict:b max_stretch:n min_density:n max_density:n"),
 ("uv.bake","Rasterize active or named UV set as local normal, chart, albedo, paint or position PNG returned as base64. Requires clean atlas.","id:s! name:s mode:s resolution:i"),
 ("geometry.edges","Page undirected edges with connected faces, lengths and angles between adjacent normals in degrees. Optional min_angle isolates creases.","id:s! unit:s! min_angle:n start:i count:i world:b frame:n"),
 ("geometry.slide","Move vertices along edges using [{index,toward,fraction}] and a matching fingerprint. Signed fraction must have magnitude below 1.","id:s! fingerprint:s! moves:a!"),
 ("geometry.split","Keep the capped positive half in id and copy the negative half to new_id. Uses local plane normal and offset.","id:s! new_id:s! unit:s! axis:v! offset:n!"),
 ("geometry.deviation","Sample both meshes' vertices and face centroids against the opposite triangle surface. Returns RMS, maximum and worst witnesses. Optional tolerance gates a batch inspection. Set bounded=true to require a full triangle coverage bound in double precision. Unresolved bounds fail the gate. depth=0..24 (default 12).","id:s! other:s! unit:s! world:b frame:n tolerance:n bounded:b depth:i"),
 ("geometry.topology","Audit evaluated triangle mesh connectivity, winding, edge lengths, degeneracies, Euler characteristic, genus, components and local geometry fingerprint. Does not certify self-intersection freedom.","id:s! unit:s! world:b frame:n"),
 ("geometry.faces","Page indexed triangles with centroids, areas and normals. Optional direction + angle (degrees), center + radius filters. Use returned local fingerprint for edits.","id:s! unit:s! world:b frame:n start:i count:i direction:v angle:n center:v radius:n"),
 ("sculpt.inspect","Page vertices with normals, neighbors, valence and approximate signed curvature. Filter by radius and/or direction cone. Local by default.","id:s! unit:s! world:b frame:n start:i count:i direction:v angle:n center:v radius:n"),
 ("geometry.region","Inset and/or extrude a coplanar patch by indexed triangles, guarded by fingerprint. Inset is a fraction [0,1) toward centroid. Use a single convex patch.","id:s! unit:s! faces:a! fingerprint:s! inset:n distance:n"),
 ("geometry.trim","Plane cut. Keep local dot(position, normalized axis) >= offset and cap the cut.","id:s! unit:s! axis:v! offset:n!"),
 ("geometry.loft","Join ordered rings of matching vertex count. Convex end rings, counterclockwise looking back along path. Local coordinates in unit.","id:s! unit:s! rings:a! material:s"),
 ("geometry.sweep","Parallel transported tube along points. Use radius or per-point radii. Twist is total degrees.","id:s! unit:s! points:a! radius:n radii:a segments:i twist:n material:s"),
 ("geometry.deform","Localized-coordinate twist or bend (amount in degrees over span), taper (relative), shear or wave (length), displace (seeded noise amplitude). Subdivide first.","id:s! unit:s! mode:s! amount:n! span:n! center:v axis:v side:v seed:i octaves:i"),
 ("geometry.lattice","Trilinear cage. Supply 8 XYZ offsets, corner order uses bit 0 for X, bit 1 for Y, bit 2 for Z.","id:s! unit:s! offsets:a!"),
 ("geometry.shrinkwrap","Move vertices toward closest triangles of tool in this object's local frame. Optional maximum projection distance.","id:s! unit:s! tool:s! strength:n limit:n"),
 ("geometry.radial","Repeat around local Z with radius, phase degrees and optional center. Union results.","id:s! unit:s! count:i! radius:n! phase:n center:v"),
 ("geometry.remesh","Reconstruct via signed distance sampling. Optional outward offset and internal shell wall at least 2 cells thick. Recheck measurements.","id:s! unit:s! cell:n! offset:n wall:n"),
 ("geometry.bake","Create a new independent local mesh from evaluated geometry, excluding pose and skin. Original object remains editable.","id:s! new_id:s!"),
 ("sculpt.adaptive","Split edges longer than length touching local sphere. Retriangulates adjoining faces without cracks. Up to 8 passes.","id:s! unit:s! center:v! radius:n! length:n! levels:i!"),
 ("sculpt.layer","Append a named nondestructive layer of local strokes. Masks affect later strokes within this layer. Optional adaptive edge_length and levels. Rejects normal reversals by default.","id:s! unit:s! name:s! strokes:a! symmetry:s opacity:n edge_length:n levels:i max_displacement:n require_effect:b reject_flips:b fingerprint:s"),
 ("sculpt.stroke","Insert, replace or remove one stroke in a sculpt layer. Index and stroke_index are zero based.","id:s! index:i! action:s! stroke_index:i! stroke:o"),
 ("modifier.inspect","Inspect source, ordered modifiers and evaluation report including measured sculpt effects.","id:s!"),
 ("modifier.update","Patch parameters on an existing modifier. Preserve its type. Set disabled to bypass. Use revision via project.batch for concurrent edits.","id:s! index:i! patch:o!"),
 ("modifier.move","Reorder the modifier stack by zero-based final index. Indexed modifiers reject stale input.","id:s! index:i! to:i!"),
 ("modifier.remove","Remove an operation or sculpt layer by index.","id:s! index:i!"),
 ("procedural.terrain","Seeded closed heightfield. size is [width,depth,base thickness], amplitude < thickness. frequency in cycles across extent.","id:s! unit:s! size:v! resolution:i! amplitude:n! seed:i! frequency:n octaves:i material:s"),
 ("procedural.metaballs","Smooth union of balls with center and radius. cell is field resolution and blend controls fusion.","id:s! unit:s! balls:a! cell:n! blend:n material:s"),
 ("procedural.create","Create editable geometry DAG. nodes maps names to {type,input?,tool?,args?}. Reference parameters with $name and scalar math nodes with @name. Query procedural.catalog for contracts.","id:s! unit:s! nodes:o! parameters:o output:s! material:s"),
 ("procedural.update","Patch named parameters and/or replace individual node definitions. remove lists nodes to delete. Changing output must leave every node connected.","id:s! parameters:o nodes:o remove:a remove_parameters:a output:s"),
 ("procedural.inspect","Get graph definition, per-node evaluation order, cache status, output triangle counts, volume and dependency keys.","id:s!"),
 ("procedural.catalog","List procedural node types, required inputs and evaluation conventions.",""),
];
pub fn inspection(op: &str) -> bool {
    matches!(
        op,
        "rig.inspect"
            | "animation.sample"
            | "render.audit"
            | "simulation.inspect"
            | "simulation.verify"
            | "render.device"
            | "poly.inspect"
            | "poly.loop"
            | "multires.inspect"
            | "uv.inspect"
            | "uv.project"
            | "uv.bake"
            | "material.sample"
            | "geometry.topology"
            | "geometry.faces"
            | "geometry.edges"
            | "geometry.deviation"
            | "sculpt.inspect"
            | "modifier.inspect"
            | "procedural.inspect"
            | "procedural.catalog"
    )
}
pub fn catalog() -> V {
    json!({"version":1,"coordinates":"graph unit, Z up, angles degrees. Every reference must reach output. Parameters are numbers.",
 "source":{"box":"size","cylinder":"height radius [top segments]","sphere":"radius [segments]","torus":"radius tube [segments]","extrude":"profile height [twist divisions]","lathe":"profile [segments]","curve":"points radius [segments]","mesh":"vertices faces","sweep":"points radius|radii [segments twist]","loft":"rings","terrain":"size resolution amplitude seed [frequency octaves]","metaballs":"balls cell [blend]","object":"id of scene object, including its local transform"},
 "scalar":{"math":"operation a [b]. add subtract multiply divide min max abs sqrt sin cos"},
 "unary":{"transform":"position rotation scale (all optional)","bevel":"width","trim":"axis offset","radial":"count radius [center phase]","grid":"count columns extent (xy step) [center]","array":"count offset","scatter":"count extent seed [variation center]","lattice":"offsets","subdivide":"factor [smooth]","mirror":"axis","deform":"mode amount span [axis side center octaves seed]","adaptive":"center radius length levels","remesh":"cell [offset wall]","smooth":"strength [center radius]","hull":"","decimate":"tolerance","region":"faces [distance inset]","sculpt":"strokes [opacity symmetry]"},
 "binary":{"boolean":"mode union, difference or intersection","shrinkwrap":"strength [limit]"},
 "links":"input connects a unary or binary node to geometry. tool is the second input. Arguments may contain $parameter or @mathNode as complete string values.",
 "example":{"unit":"mm","parameters":{"r":10},"nodes":{"disk":{"type":"cylinder","args":{"radius":"$r","height":3}}},"output":"disk"}})
}
fn index(a: &V, k: &str, len: usize) -> ResultT<usize> {
    let i = a[k].as_u64().ok_or("expected nonnegative index")? as usize;
    if i >= len {
        return Err(format!("{k} out of range").into());
    }
    Ok(i)
}
pub fn apply(objects: &mut V, op: &str, mut a: V) -> ResultT<()> {
    let id = a["id"].as_str().unwrap().to_string();
    a.as_object_mut().unwrap().remove("id");
    let kind = op.split('.').nth(1).unwrap();
    if matches!(
        op,
        "geometry.loft"
            | "geometry.sweep"
            | "procedural.terrain"
            | "procedural.metaballs"
            | "procedural.create"
    ) {
        if objects.get(&id).is_some() {
            return Err("duplicate object".into());
        }
        if op == "procedural.create" {
            let material = a.as_object_mut().unwrap().remove("material");
            a["version"] = json!(1);
            if a.get("parameters").is_none() {
                a["parameters"] = json!({});
            }
            objects[&id] = json!({"kind":"graph","graph":a});
            if let Some(mat) = material {
                objects[&id]["material"] = mat
            }
        } else {
            a["kind"] = json!(kind);
            a["model_unit"] = a.as_object_mut().unwrap().remove("unit").unwrap();
            objects[&id] = a;
        }
        return Ok(());
    }
    if op == "geometry.split" {
        let new = a["new_id"].as_str().unwrap();
        if objects.get(new).is_some() {
            return Err("duplicate object".into());
        }
        let original = objects.get(&id).ok_or("unknown object")?.clone();
        objects[new] = original;
        let axis: Vec<f64> = a["axis"]
            .as_array()
            .unwrap()
            .iter()
            .map(|v| -v.as_f64().unwrap())
            .collect();
        apply(
            objects,
            "geometry.trim",
            json!({"id":id,"axis":a["axis"],"unit":a["unit"],"offset":a["offset"]}),
        )?;
        return apply(
            objects,
            "geometry.trim",
            json!({"id":new,"axis":axis,"unit":a["unit"],"offset":-a["offset"].as_f64().unwrap()}),
        );
    }
    let o = objects.get_mut(&id).ok_or("unknown object")?;
    if op == "procedural.update" {
        if o["kind"] != "graph" {
            return Err("not a graph".into());
        }
        let g = &mut o["graph"];
        for key in ["parameters", "nodes"] {
            if let Some(patch) = a[key].as_object() {
                for (k, v) in patch {
                    g[key][k] = v.clone()
                }
            }
        }
        if let Some(names) = a["remove"].as_array() {
            for name in names {
                g["nodes"]
                    .as_object_mut()
                    .ok_or("invalid graph")?
                    .remove(name.as_str().ok_or("invalid node name")?)
                    .ok_or("unknown node")?;
            }
        }
        if let Some(names) = a["remove_parameters"].as_array() {
            for key in names {
                g["parameters"]
                    .as_object_mut()
                    .ok_or("invalid parameters")?
                    .remove(key.as_str().ok_or("parameter name required")?)
                    .ok_or("missing parameter")?;
            }
        }
        if let Some(output) = a.get("output") {
            g["output"] = output.clone()
        }
        return Ok(());
    }
    if o["modifiers"].is_null() {
        o["modifiers"] = json!([])
    }
    let stack = o["modifiers"]
        .as_array_mut()
        .ok_or("modifier list required")?;
    if op.starts_with("modifier.") || op == "sculpt.stroke" {
        let i = index(&a, "index", stack.len())?;
        match op {
            "modifier.move" => {
                let to = index(&a, "to", stack.len())?;
                let entry = stack.remove(i);
                stack.insert(to, entry);
            }
            "modifier.remove" => {
                stack.remove(i);
            }
            "modifier.update" => {
                for (k, v) in a["patch"].as_object().unwrap() {
                    if k == "type" || k == "id" || k == "fingerprint" {
                        return Err("replace the modifier to change identity or binding".into());
                    }
                    if k == "disabled" && !v.is_boolean() {
                        return Err("disabled must be boolean".into());
                    }
                    if k != "disabled" {
                        let kind = stack[i]["type"].as_str().ok_or("invalid modifier type")?;
                        let method = match kind {
                            "sculpt" => "sculpt.layer".to_owned(),
                            "brush" => "sculpt.apply_brush".to_owned(),
                            "smooth" => "sculpt.smooth".to_owned(),
                            _ => format!("geometry.{kind}"),
                        };
                        schema::validate_fields(&method, &json!({(k):v}), true)?;
                    }
                    stack[i][k] = v.clone();
                }
            }
            "sculpt.stroke" => {
                if stack[i]["type"] != "sculpt" {
                    return Err("select a sculpt layer".into());
                }
                let strokes = stack[i]["strokes"]
                    .as_array_mut()
                    .ok_or("missing strokes")?;
                let action = a["action"].as_str().unwrap();
                let j = index(
                    &a,
                    "stroke_index",
                    strokes.len() + usize::from(action == "insert"),
                )?;
                if action != "remove" && !a["stroke"].is_object() {
                    return Err("stroke definition required".into());
                }
                match action {
                    "insert" => strokes.insert(j, a["stroke"].clone()),
                    "replace" => strokes[j] = a["stroke"].clone(),
                    "remove" => {
                        strokes.remove(j);
                    }
                    _ => return Err("expected insert, replace or remove".into()),
                }
            }
            _ => return Err("expected modifier operation".into()),
        }
    } else {
        if op == "sculpt.layer"
            && stack
                .iter()
                .any(|x| x["type"] == "sculpt" && x["name"] == a["name"])
        {
            return Err("duplicate layer name".into());
        }
        a["type"] = json!(if op == "sculpt.layer" { "sculpt" } else { kind });
        stack.push(a);
    }
    Ok(())
}
