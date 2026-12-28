mod boot; mod png; mod sha;
use std::process::exit;

// cap ENTRADA.fb SALIDA.png : framebuffer RGBX 608x1024 -> PNG recortado a 600x1024
fn cap(a: &[String]) -> Result<(), String> {
    if a.len() != 2 { return Err("uso: cap ENTRADA.fb SALIDA.png".into()); }
    let b = std::fs::read(&a[0]).map_err(|e| format!("{}: {}", a[0], e))?;
    if b.len() < 2490368 { return Err(format!("{}: framebuffer incompleto ({} bytes, hacen falta 2490368)", a[0], b.len())); }
    let mut rgb = Vec::with_capacity(600 * 1024 * 3);
    for y in 0..1024 { for x in 0..600 { let o = (y * 608 + x) * 4; rgb.extend(&b[o..o + 3]); } }
    png::escribe(&a[1], 600, 1024, &rgb)
}

// hoja DIR SALIDA n1 n2 ... : junta DIR/n.png en 400x683 por columna, fondo rojo
fn hoja(a: &[String]) -> Result<(), String> {
    if a.len() < 3 { return Err("uso: hoja DIR SALIDA n1 n2 ...".into()); }
    let (d, nombres) = (&a[0], &a[2..]);
    let (ow, oh, cw) = (410 * nombres.len(), 683usize, 400usize);
    let mut o = [255u8, 0, 0].repeat(ow * oh);
    for (i, n) in nombres.iter().enumerate() {
        let im = png::lee(&format!("{}/{}.png", d, n))?;
        // reduccion/ampliacion por promedio de area (caja con pesos fraccionarios)
        let (sx, sy) = (im.w as f64 / cw as f64, im.h as f64 / oh as f64);
        for y in 0..oh { for x in 0..cw {
            let (x0, x1, y0, y1) = (x as f64 * sx, (x as f64 + 1.0) * sx, y as f64 * sy, (y as f64 + 1.0) * sy);
            let mut acc = [0f64; 3]; let mut wt = 0f64;
            for yy in y0.floor() as usize..(y1.ceil() as usize).min(im.h) {
                let wy = (yy as f64 + 1.0).min(y1) - (yy as f64).max(y0);
                for xx in x0.floor() as usize..(x1.ceil() as usize).min(im.w) {
                    let w = wy * ((xx as f64 + 1.0).min(x1) - (xx as f64).max(x0));
                    for c in 0..3 { acc[c] += w * im.rgb[(yy * im.w + xx) * 3 + c] as f64; } wt += w;
                }
            }
            for c in 0..3 { o[(y * ow + i * 410 + x) * 3 + c] = if wt > 0.0 { (acc[c] / wt + 0.5) as u8 } else { 0 }; }
        } }
    }
    png::escribe(&format!("{}/{}.png", d, a[1]), ow, oh, &o)
}

// comparar SALIDA.yuv REF.yuv [bytes_por_frame] : empareja cada frame con el mas parecido de REF (MSE)
fn comparar(a: &[String]) -> Result<(), String> {
    if a.len() < 2 { return Err("uso: comparar salida.yuv ref.yuv [bytes_por_frame]".into()); }
    let fs: usize = match a.get(2) { Some(s) => s.parse().map_err(|_| "tamano de frame invalido")?, None => 345600 };
    let rd = |p: &String| -> Result<Vec<u8>, String> { let d = std::fs::read(p).map_err(|e| format!("{}: {}", p, e))?;
        if fs == 0 || d.len() % fs != 0 { return Err(format!("{}: {} bytes no es multiplo de {}", p, d.len(), fs)); } Ok(d) };
    let (o, r) = (rd(&a[0])?, rd(&a[1])?);
    let (no, nr) = (o.len() / fs, r.len() / fs);
    let mut m: Vec<(usize, f64)> = vec![];
    for i in 0..no {
        let f = &o[i * fs..(i + 1) * fs]; let (mut bk, mut bs) = (0usize, u64::MAX);
        for k in 0..nr { let g = &r[k * fs..(k + 1) * fs];
            let s: u64 = f.iter().zip(g).map(|(&x, &y)| { let d = x as i64 - y as i64; (d * d) as u64 }).sum();
            if s < bs { bs = s; bk = k; } }
        m.push((bk, format!("{:.2}", bs as f64 / fs as f64).parse::<f64>().unwrap()));
    }
    let fmt = |v: &[(usize, f64)]| format!("[{}]", v.iter().map(|(k, d)| format!("({}, {:?})", k, d)).collect::<Vec<_>>().join(", "));
    println!("{} {} {}", no, nr, fmt(&m[..m.len().min(30)]));
    let inex: Vec<(usize, (usize, f64))> = m.iter().cloned().enumerate().filter(|(_, x)| x.1 > 0.0).take(20).collect();
    println!("inexactos [{}]", inex.iter().map(|(i, (k, d))| format!("({}, ({}, {:?}))", i, k, d)).collect::<Vec<_>>().join(", "));
    let usados: std::collections::BTreeSet<usize> = m.iter().map(|x| x.0).collect();
    println!("faltan {:?}", (0..nr).filter(|k| !usados.contains(k)).collect::<Vec<_>>());
    Ok(())
}

fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let r = match a.first().map(|s| s.as_str()) {
        Some("cap") => cap(&a[1..]), Some("hoja") => hoja(&a[1..]), Some("comparar") => comparar(&a[1..]),
        Some("reempaquetar") => boot::reempaquetar(&a[1..]),
        Some("verificar") => match boot::verificar(&a[1..]) { Ok(true) => Ok(()), Ok(false) => exit(1), Err(e) => Err(e) },
        _ => Err("uso: lector-pc cap|hoja|comparar|reempaquetar|verificar ...".into()),
    };
    if let Err(e) = r { eprintln!("lector-pc: {}", e); exit(1); }
}
