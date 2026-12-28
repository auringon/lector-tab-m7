#!/bin/sh
# Uso: verificar-boot.sh ORIGINAL.img NUEVO.img
# Comprueba: magic, tamano <= 16 MiB, cabecera (version, page, offsets) y kernel+DTB identicos.
set -eu
[ $# -eq 2 ] || { sed -n '2,3p' "$0"; exit 1; }
python3 -I - "$1" "$2" <<'PY'
import sys, struct, hashlib
def leer(p):
    d = open(p, 'rb').read()
    assert d[:8] == b'ANDROID!', p + ': sin magic'
    f = struct.unpack('<10I', d[8:48]); ps = f[7]
    k = d[ps:ps+f[0]]
    return d, f, k, d[64:64+512].split(b'\0')[0].decode()
a, fa, ka, ca = leer(sys.argv[1]); b, fb, kb, cb = leer(sys.argv[2])
ok = True
def chk(n, c, m=''):
    global ok; ok &= bool(c); print(('OK   ' if c else 'FALLA'), n, m)
chk('tamano <= 16 MiB', len(b) <= 16*1024*1024, len(b))
chk('version de cabecera igual', fa[8] == fb[8], fb[8])
chk('page size 2048', fb[7] == 2048)
chk('kernel_addr/tags/ramdisk_addr iguales', (fa[1], fa[3], fa[5], fa[6]) == (fb[1], fb[3], fb[5], fb[6]))
chk('kernel+DTB identico (sha256)', hashlib.sha256(ka).digest() == hashlib.sha256(kb).digest(), hashlib.sha256(kb).hexdigest())
chk('os_version igual', fa[9] == fb[9])
print('cmdline original:', ca); print('cmdline nueva   :', cb)
print('ramdisk original/nuevo:', fa[2], '/', fb[2])
sys.exit(0 if ok else 1)
PY
