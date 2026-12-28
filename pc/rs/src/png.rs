// PNG minimo: codifica RGB 8 bit (LZ77 + Huffman fijo) y decodifica PNG no entrelazados de 8 bit.
pub struct Img { pub w: usize, pub h: usize, pub rgb: Vec<u8> }

fn crc32(d: &[u8]) -> u32 {
    let mut t = [0u32; 256];
    for n in 0..256u32 { let mut c = n; for _ in 0..8 { c = if c & 1 != 0 { 0xEDB88320 ^ (c >> 1) } else { c >> 1 }; } t[n as usize] = c; }
    let mut c = 0xFFFF_FFFFu32;
    for &b in d { c = t[((c ^ b as u32) & 0xFF) as usize] ^ (c >> 8); }
    c ^ 0xFFFF_FFFF
}
fn adler(d: &[u8]) -> u32 {
    let (mut a, mut b) = (1u32, 0u32);
    for ch in d.chunks(5552) { for &x in ch { a += x as u32; b += a; } a %= 65521; b %= 65521; }
    (b << 16) | a
}

struct Bits { out: Vec<u8>, acc: u64, n: u32 }
impl Bits {
    fn put(&mut self, v: u32, n: u32) { self.acc |= (v as u64) << self.n; self.n += n; while self.n >= 8 { self.out.push(self.acc as u8); self.acc >>= 8; self.n -= 8; } }
    fn huff(&mut self, code: u32, n: u32) { let mut r = 0; for i in 0..n { if code >> i & 1 != 0 { r |= 1 << (n - 1 - i); } } self.put(r, n); }
    fn lit(&mut self, s: u32) {
        match s { 0..=143 => self.huff(0x30 + s, 8), 144..=255 => self.huff(0x190 + s - 144, 9), 256..=279 => self.huff(s - 256, 7), _ => self.huff(0xC0 + s - 280, 8) }
    }
}
const LB: [u32; 29] = [3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258];
const LE: [u32; 29] = [0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0];
const DB: [u32; 30] = [1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577];
const DE: [u32; 30] = [0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13];

fn deflate(d: &[u8]) -> Vec<u8> {
    let mut b = Bits { out: Vec::new(), acc: 0, n: 0 };
    b.put(1, 1); b.put(1, 2);
    let mut head = vec![usize::MAX; 1 << 15];
    let mut prev = vec![usize::MAX; d.len()];
    let h3 = |i: usize| ((d[i] as usize) << 10 ^ (d[i + 1] as usize) << 5 ^ d[i + 2] as usize) & 0x7FFF;
    let mut i = 0;
    while i < d.len() {
        let (mut bl, mut bd) = (0usize, 0usize);
        if i + 3 <= d.len() {
            let mut c = head[h3(i)]; let mut tries = 0;
            while c != usize::MAX && i - c <= 32768 && tries < 16 {
                let mut l = 0; while l < 258 && i + l < d.len() && d[c + l] == d[i + l] { l += 1; }
                if l > bl { bl = l; bd = i - c; }
                c = prev[c]; tries += 1;
            }
        }
        let n = if bl >= 3 { bl } else { 1 };
        if bl >= 3 {
            let li = LB.iter().rposition(|&x| x <= bl as u32).unwrap();
            b.lit(257 + li as u32); b.put(bl as u32 - LB[li], LE[li]);
            let di = DB.iter().rposition(|&x| x <= bd as u32).unwrap();
            b.huff(di as u32, 5); b.put(bd as u32 - DB[di], DE[di]);
        } else { b.lit(d[i] as u32); }
        for k in i..i + n { if k + 3 <= d.len() { let h = h3(k); prev[k] = head[h]; head[h] = k; } }
        i += n;
    }
    b.lit(256);
    if b.n > 0 { b.put(0, 8 - b.n); }
    b.out
}

pub fn escribe(p: &str, w: usize, h: usize, rgb: &[u8]) -> Result<(), String> {
    let mut raw = Vec::with_capacity((w * 3 + 1) * h);
    for y in 0..h {
        raw.push(2);
        for x in 0..w * 3 { let u = if y > 0 { rgb[(y - 1) * w * 3 + x] } else { 0 }; raw.push(rgb[y * w * 3 + x].wrapping_sub(u)); }
    }
    let mut z = vec![0x78, 0x01]; z.extend(deflate(&raw)); z.extend(adler(&raw).to_be_bytes());
    let mut o = vec![0x89, b'P', b'N', b'G', 13, 10, 26, 10];
    let mut ch = |t: &[u8; 4], d: &[u8]| {
        o.extend((d.len() as u32).to_be_bytes()); let mut c = t.to_vec(); c.extend(d);
        o.extend(&c); o.extend(crc32(&c).to_be_bytes());
    };
    let mut ihdr = Vec::new(); ihdr.extend((w as u32).to_be_bytes()); ihdr.extend((h as u32).to_be_bytes()); ihdr.extend([8, 2, 0, 0, 0]);
    ch(b"IHDR", &ihdr); ch(b"IDAT", &z); ch(b"IEND", &[]);
    std::fs::write(p, o).map_err(|e| format!("{}: {}", p, e))
}

// ---- inflate ----
struct Rd<'a> { d: &'a [u8], pos: usize, acc: u32, n: u32 }
impl<'a> Rd<'a> {
    fn bits(&mut self, k: u32) -> Result<u32, String> {
        while self.n < k { let b = *self.d.get(self.pos).ok_or("zlib truncado")?; self.pos += 1; self.acc |= (b as u32) << self.n; self.n += 8; }
        let v = self.acc & ((1u64 << k) - 1) as u32; self.acc >>= k; self.n -= k; Ok(v)
    }
}
struct Huf { cnt: [u16; 16], sym: Vec<u16> }
fn huf(l: &[u8]) -> Huf {
    let mut cnt = [0u16; 16]; for &x in l { cnt[x as usize] += 1; } cnt[0] = 0;
    let mut off = [0u16; 16]; for i in 1..15 { off[i + 1] = off[i] + cnt[i]; }
    let mut sym = vec![0u16; l.len()];
    for (s, &x) in l.iter().enumerate() { if x != 0 { sym[off[x as usize] as usize] = s as u16; off[x as usize] += 1; } }
    Huf { cnt, sym }
}
fn dec(r: &mut Rd, h: &Huf) -> Result<usize, String> {
    let (mut code, mut first, mut idx) = (0i32, 0i32, 0i32);
    for len in 1..16 {
        code |= r.bits(1)? as i32; let c = h.cnt[len] as i32;
        if code - c < first { return Ok(h.sym[(idx + (code - first)) as usize] as usize); }
        idx += c; first += c; first <<= 1; code <<= 1;
    }
    Err("codigo huffman invalido".into())
}
fn inflate(d: &[u8]) -> Result<Vec<u8>, String> {
    let mut r = Rd { d, pos: 2, acc: 0, n: 0 };
    let mut o: Vec<u8> = Vec::new();
    loop {
        let fin = r.bits(1)?; let t = r.bits(2)?;
        if t == 0 {
            r.acc = 0; r.n = 0;
            let l = *d.get(r.pos).ok_or("truncado")? as usize | (*d.get(r.pos + 1).ok_or("truncado")? as usize) << 8; r.pos += 4;
            o.extend(d.get(r.pos..r.pos + l).ok_or("truncado")?); r.pos += l;
        } else if t < 3 {
            let (lh, dh);
            if t == 1 {
                let mut l = [8u8; 288]; for i in 144..256 { l[i] = 9; } for i in 256..280 { l[i] = 7; }
                lh = huf(&l); dh = huf(&[5u8; 30]);
            } else {
                let (nl, nd, nc) = (r.bits(5)? as usize + 257, r.bits(5)? as usize + 1, r.bits(4)? as usize + 4);
                const OR: [usize; 19] = [16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15];
                let mut cl = [0u8; 19]; for i in 0..nc { cl[OR[i]] = r.bits(3)? as u8; }
                let ch = huf(&cl); let mut l = vec![0u8; nl + nd]; let mut i = 0;
                while i < nl + nd {
                    let s = dec(&mut r, &ch)?;
                    if s < 16 { l[i] = s as u8; i += 1; } else {
                        let (v, rep) = match s { 16 => (*l.get(i.wrapping_sub(1)).ok_or("zlib")?, 3 + r.bits(2)?), 17 => (0, 3 + r.bits(3)?), _ => (0, 11 + r.bits(7)?) };
                        for _ in 0..rep { if i < l.len() { l[i] = v; i += 1; } }
                    }
                }
                lh = huf(&l[..nl]); dh = huf(&l[nl..]);
            }
            loop {
                let s = dec(&mut r, &lh)?;
                if s < 256 { o.push(s as u8); } else if s == 256 { break; } else {
                    let s = s - 257; if s >= 29 { return Err("zlib: longitud".into()); }
                    let len = (LB[s] + r.bits(LE[s])?) as usize;
                    let ds = dec(&mut r, &dh)?; if ds >= 30 { return Err("zlib: distancia".into()); }
                    let dist = (DB[ds] + r.bits(DE[ds])?) as usize;
                    if dist > o.len() { return Err("zlib: distancia".into()); }
                    for _ in 0..len { let b = o[o.len() - dist]; o.push(b); }
                }
            }
        } else { return Err("zlib: bloque invalido".into()); }
        if fin == 1 { return Ok(o); }
    }
}

pub fn lee(p: &str) -> Result<Img, String> {
    let d = std::fs::read(p).map_err(|e| format!("{}: {}", p, e))?;
    if d.len() < 8 || &d[..8] != b"\x89PNG\r\n\x1a\n" { return Err(format!("{}: no es PNG", p)); }
    let (mut i, mut w, mut h, mut ct, mut pal, mut z) = (8, 0usize, 0usize, 0u8, Vec::new(), Vec::new());
    while i + 8 <= d.len() {
        let n = u32::from_be_bytes(d[i..i + 4].try_into().unwrap()) as usize; let t = &d[i + 4..i + 8];
        let c = d.get(i + 8..i + 8 + n).ok_or("PNG truncado")?;
        match t {
            b"IHDR" => { w = u32::from_be_bytes(c[0..4].try_into().unwrap()) as usize; h = u32::from_be_bytes(c[4..8].try_into().unwrap()) as usize;
                if c[8] != 8 || c[12] != 0 { return Err(format!("{}: solo PNG de 8 bit sin entrelazar", p)); } ct = c[9]; }
            b"PLTE" => pal = c.to_vec(),
            b"IDAT" => z.extend(c),
            _ => {}
        }
        i += 12 + n;
    }
    let bpp = match ct { 0 | 3 => 1, 2 => 3, 4 => 2, 6 => 4, _ => return Err("tipo de color PNG no soportado".into()) };
    let raw = inflate(&z)?; let st = w * bpp;
    if raw.len() < (st + 1) * h { return Err(format!("{}: datos PNG incompletos", p)); }
    let mut px = vec![0u8; st * h];
    for y in 0..h {
        let f = raw[y * (st + 1)]; let s = &raw[y * (st + 1) + 1..(y + 1) * (st + 1)];
        for x in 0..st {
            let a = if x >= bpp { px[y * st + x - bpp] as i32 } else { 0 };
            let b = if y > 0 { px[(y - 1) * st + x] as i32 } else { 0 };
            let c = if x >= bpp && y > 0 { px[(y - 1) * st + x - bpp] as i32 } else { 0 };
            let p = match f { 0 => 0, 1 => a, 2 => b, 3 => (a + b) / 2, 4 => { let q = a + b - c; let (pa, pb, pc) = ((q - a).abs(), (q - b).abs(), (q - c).abs()); if pa <= pb && pa <= pc { a } else if pb <= pc { b } else { c } }, _ => return Err("filtro PNG invalido".into()) };
            px[y * st + x] = s[x].wrapping_add(p as u8);
        }
    }
    let mut rgb = Vec::with_capacity(w * h * 3);
    for k in 0..w * h {
        let q = &px[k * bpp..];
        match ct { 0 | 4 => rgb.extend([q[0]; 3]), 3 => { let j = q[0] as usize * 3; rgb.extend(pal.get(j..j + 3).ok_or("paleta")?) }, _ => rgb.extend(&q[..3]) }
    }
    Ok(Img { w, h, rgb })
}
