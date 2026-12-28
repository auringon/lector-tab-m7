// boot.img de Android (cabecera v0/v1/v2): reempaquetar y verificar. Mismo comportamiento que los .py originales.
use crate::sha::{hex, sha1, sha256};
const HLEN: usize = 8 + 40 + 16 + 512 + 32 + 1024;

fn u32le(d: &[u8], o: usize) -> u32 { d.get(o..o + 4).map(|b| u32::from_le_bytes(b.try_into().unwrap())).unwrap_or(0) }
fn pad(n: usize, p: usize) -> usize { (p - n % p) % p }
fn cstr(b: &[u8]) -> &[u8] { &b[..b.iter().position(|&x| x == 0).unwrap_or(b.len())] }
fn sl(d: &[u8], a: usize, n: usize) -> Vec<u8> { let a = a.min(d.len()); d[a..(a + n).min(d.len())].to_vec() }

struct H { raw: Vec<u8>, kaddr: u32, raddr: u32, saddr: u32, taddr: u32, page: u32, ver: u32, os: u32,
    name: Vec<u8>, cmd: Vec<u8>, extra: Vec<u8>, rec_off: u64, hsize: u32, dtb_addr: u64,
    kernel: Vec<u8>, ramdisk: Vec<u8>, second: Vec<u8>, rec: Vec<u8>, dtb: Vec<u8> }

fn parse(d: Vec<u8>) -> Result<H, String> {
    if d.len() < HLEN || &d[..8] != b"ANDROID!" { return Err("no es un boot.img (falta ANDROID!)".into()); }
    let f = |i: usize| u32le(&d, 8 + 4 * i);
    let (ksize, rsize, ssize, page, ver) = (f(0), f(2), f(4), f(7), f(8));
    if page == 0 { return Err("page size 0".into()); }
    let (mut rec_size, mut rec_off, mut hsize, mut dtb_size, mut dtb_addr) = (0u32, 0u64, 0u32, 0u32, 0u64);
    if ver >= 1 { rec_size = u32le(&d, HLEN); rec_off = u32le(&d, HLEN + 4) as u64 | (u32le(&d, HLEN + 8) as u64) << 32; hsize = u32le(&d, HLEN + 12); }
    if ver >= 2 { dtb_size = u32le(&d, HLEN + 16); dtb_addr = u32le(&d, HLEN + 20) as u64 | (u32le(&d, HLEN + 24) as u64) << 32; }
    let ps = page as usize; let mut off = ps;
    let mut take = |n: u32| { let b = sl(&d, off, n as usize); off += n as usize + pad(n as usize, ps); b };
    let kernel = take(ksize); let ramdisk = take(rsize); let second = take(ssize);
    let rec = if ver >= 1 { take(rec_size) } else { vec![] }; let dtb = if ver >= 2 { take(dtb_size) } else { vec![] };
    Ok(H { kaddr: f(1), raddr: f(3), saddr: f(5), taddr: f(6), page, ver, os: f(9), name: d[48..64].to_vec(), cmd: d[64..576].to_vec(),
        extra: d[HLEN - 1024..HLEN].to_vec(), rec_off, hsize, dtb_addr, kernel, ramdisk, second, rec, dtb, raw: d })
}

fn build(h: &H, cmdline: &str, ramdisk: &[u8], total: usize) -> Result<Vec<u8>, String> {
    let cmd = cmdline.as_bytes();
    if cmd.len() > 512 + 1024 - 1 { return Err("cmdline demasiado larga".into()); }
    let (c1, c2) = cmd.split_at(cmd.len().min(511));
    let mut s = Vec::new();
    for b in [&h.kernel[..], ramdisk, &h.second[..]] { s.extend(b); s.extend((b.len() as u32).to_le_bytes()); }
    if h.ver >= 1 { s.extend(&h.rec); s.extend((h.rec.len() as u32).to_le_bytes()); }
    if h.ver >= 2 { s.extend(&h.dtb); s.extend((h.dtb.len() as u32).to_le_bytes()); }
    let mut ident = sha1(&s).to_vec(); ident.resize(32, 0);
    let fix = |v: &[u8], n: usize| { let mut x = v.to_vec(); x.resize(n, 0); x };
    let mut hdr = b"ANDROID!".to_vec();
    for v in [h.kernel.len() as u32, h.kaddr, ramdisk.len() as u32, h.raddr, h.second.len() as u32, h.saddr, h.taddr, h.page, h.ver, h.os] { hdr.extend(v.to_le_bytes()); }
    hdr.extend(fix(&h.name, 16)); hdr.extend(fix(c1, 512)); hdr.extend(ident); hdr.extend(fix(c2, 1024));
    if h.ver >= 1 { hdr.extend((h.rec.len() as u32).to_le_bytes()); hdr.extend(h.rec_off.to_le_bytes()); hdr.extend(h.hsize.to_le_bytes()); }
    if h.ver >= 2 { hdr.extend((h.dtb.len() as u32).to_le_bytes()); hdr.extend(h.dtb_addr.to_le_bytes()); }
    let ps = h.page as usize;
    let mut out = hdr.clone(); out.resize(hdr.len() + pad(hdr.len(), ps), 0);
    for b in [&h.kernel[..], ramdisk, &h.second[..], &h.rec[..], &h.dtb[..]] { out.extend(b); out.resize(out.len() + pad(b.len(), ps), 0); }
    avb(h, out, total)
}

fn avb(h: &H, out: Vec<u8>, total: usize) -> Result<Vec<u8>, String> {
    let raw = &h.raw; let total = if total == 0 { raw.len() } else { total };
    let ft = &raw[raw.len() - 64..];
    if &ft[..4] != b"AVBf" {
        if out.len() > total { return Err(format!("el resultado excede {} bytes", total)); }
        let mut o = out; o.resize(total, 0); return Ok(o);
    }
    let be = |a: usize| u64::from_be_bytes(ft[a..a + 8].try_into().unwrap());
    let (voff, vsize) = (be(20) as usize, be(28) as usize);
    let blob = sl(raw, voff, vsize);
    let voff2 = out.len() + pad(out.len(), 4096);
    if voff2 + blob.len() > total - 64 { return Err(format!("el resultado no cabe junto al pie AVB ({} bytes)", total)); }
    let mut ft2 = ft[..12].to_vec(); ft2.extend((out.len() as u64).to_be_bytes()); ft2.extend((voff2 as u64).to_be_bytes()); ft2.extend((vsize as u64).to_be_bytes()); ft2.extend(&ft[36..]);
    let mut res = vec![0u8; total];
    res[..out.len()].copy_from_slice(&out); res[voff2..voff2 + blob.len()].copy_from_slice(&blob); res[total - 64..].copy_from_slice(&ft2);
    Ok(res)
}

pub fn reempaquetar(a: &[String]) -> Result<(), String> {
    let (mut pos, mut cmdline, mut agregar, mut ramdisk, mut extraer, mut tam, mut info) = (vec![], None, String::new(), None, None, 16usize * 1024 * 1024, false);
    let mut i = 0;
    while i < a.len() {
        let val = |i: &mut usize| { *i += 1; a.get(*i).cloned().ok_or(format!("falta valor para {}", a[*i - 1])) };
        match a[i].as_str() {
            "--cmdline" => cmdline = Some(val(&mut i)?), "--agregar" => agregar = val(&mut i)?, "--ramdisk" => ramdisk = Some(val(&mut i)?),
            "--extraer" => extraer = Some(val(&mut i)?), "--tam" => tam = val(&mut i)?.parse().map_err(|_| "--tam invalido")?, "--info" => info = true,
            x if x.starts_with("--") => return Err(format!("opcion desconocida {}", x)), x => pos.push(x.to_string()),
        }
        i += 1;
    }
    if pos.len() != 2 { return Err("uso: reempaquetar ENTRADA.img SALIDA.img [--cmdline C] [--agregar T] [--ramdisk F] [--extraer DIR] [--tam N] [--info]".into()); }
    let h = parse(std::fs::read(&pos[0]).map_err(|e| format!("{}: {}", pos[0], e))?)?;
    let orig = String::from_utf8_lossy(&[cstr(&h.cmd), cstr(&h.extra)].concat()).to_string();
    println!("version={} page={} kernel={} ramdisk={} kaddr=0x{:x} raddr=0x{:x} tags=0x{:x} os=0x{:x}", h.ver, h.page, h.kernel.len(), h.ramdisk.len(), h.kaddr, h.raddr, h.taddr, h.os);
    println!("kernel sha256 = {}", hex(&sha256(&h.kernel)));
    println!("cmdline       = {}", orig);
    if let Some(d) = extraer {
        std::fs::create_dir_all(&d).map_err(|e| e.to_string())?;
        for (n, b) in [("kernel+dtb", h.kernel.clone()), ("ramdisk", h.ramdisk.clone()), ("cmdline.txt", format!("{}\n", orig).into_bytes())] { std::fs::write(format!("{}/{}", d, n), b).map_err(|e| e.to_string())?; }
    }
    if info { return Ok(()); }
    let canon = |p: &str| std::fs::canonicalize(p).unwrap_or_else(|_| std::path::PathBuf::from(p));
    if canon(&pos[0]) == canon(&pos[1]) { return Err("la salida no puede pisar la entrada".into()); }
    let cmd = cmdline.unwrap_or_else(|| if agregar.is_empty() { orig.clone() } else { format!("{} {}", orig, agregar) });
    let rd = match ramdisk { Some(p) => std::fs::read(&p).map_err(|e| format!("{}: {}", p, e))?, None => h.ramdisk.clone() };
    std::fs::write(&pos[1], build(&h, &cmd, &rd, tam)?).map_err(|e| e.to_string())?;
    println!("escrito {} cmdline = {}", pos[1], cmd);
    Ok(())
}

pub fn verificar(a: &[String]) -> Result<bool, String> {
    if a.len() != 2 { return Err("uso: verificar ORIGINAL.img NUEVO.img".into()); }
    let leer = |p: &String| -> Result<(Vec<u8>, Vec<u32>, Vec<u8>, String), String> {
        let d = std::fs::read(p).map_err(|e| format!("{}: {}", p, e))?;
        if d.len() < 576 || &d[..8] != b"ANDROID!" { return Err(format!("{}: sin magic", p)); }
        let f: Vec<u32> = (0..10).map(|i| u32le(&d, 8 + 4 * i)).collect();
        let k = sl(&d, f[7] as usize, f[0] as usize);
        let c = String::from_utf8_lossy(cstr(&d[64..576])).to_string();
        Ok((d, f, k, c))
    };
    let (_, fa, ka, ca) = leer(&a[0])?; let (b, fb, kb, cb) = leer(&a[1])?;
    let mut ok = true;
    let mut chk = |n: &str, c: bool, m: String| { ok &= c; println!("{} {} {}", if c { "OK   " } else { "FALLA" }, n, m); };
    chk("tamano <= 16 MiB", b.len() <= 16 * 1024 * 1024, b.len().to_string());
    chk("version de cabecera igual", fa[8] == fb[8], fb[8].to_string());
    chk("page size 2048", fb[7] == 2048, String::new());
    chk("kernel_addr/tags/ramdisk_addr iguales", (fa[1], fa[3], fa[5], fa[6]) == (fb[1], fb[3], fb[5], fb[6]), String::new());
    chk("kernel+DTB identico (sha256)", sha256(&ka) == sha256(&kb), hex(&sha256(&kb)));
    chk("os_version igual", fa[9] == fb[9], String::new());
    println!("cmdline original: {}\ncmdline nueva   : {}\nramdisk original/nuevo: {} / {}", ca, cb, fa[2], fb[2]);
    Ok(ok)
}
