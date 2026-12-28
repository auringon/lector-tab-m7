#!/usr/bin/env python3
"""Reempaqueta un boot.img de Android (cabecera v0/v1/v2) sin binarios externos.

Entrada: TU boot.img (hecho con adb/dd; no se distribuye en este repositorio).
Salida : un boot.img nuevo con el MISMO kernel (+DTB anexado), mismos offsets,
         page size y version de cabecera; solo cambia la cmdline y, opcional, el ramdisk.
Sin opciones reproduce el original byte a byte (sirve para validar la logica).
"""
import argparse, hashlib, struct, sys, os

HDR = '<8s10I16s512s32s1024s'          # hasta extra_cmdline
HLEN = struct.calcsize(HDR)

def pad(n, p): return (-n) % p

def parse(d):
    if d[:8] != b'ANDROID!': sys.exit('no es un boot.img (falta ANDROID!)')
    f = struct.unpack(HDR, d[:HLEN])
    h = dict(zip(('magic','ksize','kaddr','rsize','raddr','ssize','saddr','taddr','page','ver','os',
                  'name','cmd','id','extra'), f))
    ps = h['page']
    h['raw'] = d
    h['rec_size'] = h['rec_off'] = h['hsize'] = 0
    if h['ver'] >= 1:
        h['rec_size'], h['rec_off'], h['hsize'] = struct.unpack('<IQI', d[HLEN:HLEN+16])
    if h['ver'] >= 2:
        h['dtb_size'], h['dtb_addr'] = struct.unpack('<IQ', d[HLEN+16:HLEN+28])
    off = ps
    def take(n):
        nonlocal off
        b = d[off:off+n]; off += n + pad(n, ps); return b
    h['kernel'] = take(h['ksize']); h['ramdisk'] = take(h['rsize']); h['second'] = take(h['ssize'])
    h['rec'] = take(h['rec_size']) if h['ver'] >= 1 else b''
    h['dtb'] = take(h['dtb_size']) if h['ver'] >= 2 else b''
    return h

def build(h, cmdline, ramdisk, total):
    cmd = cmdline.encode()
    if len(cmd) > 512 + 1024 - 1: sys.exit('cmdline demasiado larga')
    c1, c2 = cmd[:511], cmd[511:]
    sha = hashlib.sha1()
    for blob in (h['kernel'], h['ramdisk'], h['second']):
        sha.update(blob); sha.update(struct.pack('<I', len(blob)))
    if h['ver'] >= 1:
        sha.update(h['rec']); sha.update(struct.pack('<I', len(h['rec'])))
    if h['ver'] >= 2:
        sha.update(h['dtb']); sha.update(struct.pack('<I', len(h['dtb'])))
    ident = sha.digest().ljust(32, b'\0')
    hdr = struct.pack(HDR, h['magic'], len(h['kernel']), h['kaddr'], len(ramdisk), h['raddr'],
                      len(h['second']), h['saddr'], h['taddr'], h['page'], h['ver'], h['os'],
                      h['name'], c1, ident, c2)
    if h['ver'] >= 1:
        hdr += struct.pack('<IQI', len(h['rec']), h['rec_off'], h['hsize'])
    if h['ver'] >= 2:
        hdr += struct.pack('<IQ', len(h['dtb']), h['dtb_addr'])
    ps = h['page']
    out = hdr + b'\0' * pad(len(hdr), ps)
    for blob in (h['kernel'], ramdisk, h['second'], h['rec'], h['dtb']):
        out += blob + b'\0' * pad(len(blob), ps)
    return avb(h, out, total)

def avb(h, out, total):
    """Conserva el pie AVB (hash footer) del original: bloque vbmeta + footer al final.
    El descriptor de hash NO se recalcula: con el bootloader desbloqueado (orange) se tolera."""
    raw = h['raw']; ft = raw[-64:]
    if not total: total = len(raw)
    if ft[:4] != b'AVBf':
        if len(out) > total: sys.exit('el resultado excede %d bytes' % total)
        return out + b'\0' * (total - len(out))
    osize, voff, vsize = struct.unpack('>QQQ', ft[12:36])
    blob = raw[voff:voff+vsize]
    voff2 = len(out) + pad(len(out), 4096)
    if voff2 + len(blob) > total - 64: sys.exit('el resultado no cabe junto al pie AVB (%d bytes)' % total)
    ft2 = ft[:12] + struct.pack('>QQQ', len(out), voff2, vsize) + ft[36:]
    res = bytearray(total)
    res[:len(out)] = out; res[voff2:voff2+len(blob)] = blob; res[-64:] = ft2
    return bytes(res)

def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('entrada', help='boot.img original (tu copia)')
    a.add_argument('salida', help='boot.img nuevo (fuera del repositorio)')
    a.add_argument('--cmdline', help='cmdline nueva (por defecto, la original)')
    a.add_argument('--agregar', default='', help='texto a anexar a la cmdline original')
    a.add_argument('--ramdisk', help='archivo ramdisk (cpio.gz) a incluir; por defecto el original')
    a.add_argument('--extraer', metavar='DIR', help='ademas, extrae kernel/ramdisk/cmdline a DIR')
    a.add_argument('--tam', type=int, default=16*1024*1024, help='tamano final (particion boot, 16 MiB)')
    a.add_argument('--info', action='store_true', help='solo mostrar la cabecera')
    x = a.parse_args()
    d = open(x.entrada, 'rb').read()
    h = parse(d)
    orig = (h['cmd'].split(b'\0')[0] + h['extra'].split(b'\0')[0]).decode()
    print('version=%d page=%d kernel=%d ramdisk=%d kaddr=0x%x raddr=0x%x tags=0x%x os=0x%x' % (
        h['ver'], h['page'], len(h['kernel']), len(h['ramdisk']), h['kaddr'], h['raddr'], h['taddr'], h['os']))
    print('kernel sha256 =', hashlib.sha256(h['kernel']).hexdigest())
    print('cmdline       =', orig)
    if x.extraer:
        os.makedirs(x.extraer, exist_ok=True)
        open(os.path.join(x.extraer, 'kernel+dtb'), 'wb').write(h['kernel'])
        open(os.path.join(x.extraer, 'ramdisk'), 'wb').write(h['ramdisk'])
        open(os.path.join(x.extraer, 'cmdline.txt'), 'w').write(orig + '\n')
    if x.info: return
    if os.path.abspath(x.salida) == os.path.abspath(x.entrada): sys.exit('la salida no puede pisar la entrada')
    cmd = x.cmdline if x.cmdline is not None else (orig + (' ' + x.agregar if x.agregar else ''))
    rd = open(x.ramdisk, 'rb').read() if x.ramdisk else h['ramdisk']
    open(x.salida, 'wb').write(build(h, cmd, rd, x.tam))
    print('escrito', x.salida, 'cmdline =', cmd)

main()
