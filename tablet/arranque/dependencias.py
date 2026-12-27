#!/usr/bin/env python3
# Que hace falta de /system para arrancar Linux (solo lee). Uso: dependencias.py RAIZ > borrar.txt
import os, re, struct, sys, glob
R = sys.argv[1].rstrip("/")
def lee(p):
    with open(p, "rb") as f: return f.read()
def necesita(p):
    d = lee(p)
    if d[:4] != b"\x7fELF" or d[4] != 1: return None
    off, = struct.unpack_from("<I", d, 28); ent, n = struct.unpack_from("<HH", d, 42)
    segs = [struct.unpack_from("<8I", d, off + i * ent) for i in range(n)]
    dyn = [s for s in segs if s[0] == 2]
    if not dyn: return []
    a = lambda v: next(v - s[2] + s[1] for s in segs if s[0] == 1 and s[2] <= v < s[2] + s[4])
    t = []; i = dyn[0][1]; strt = None
    while True:
        k, v = struct.unpack_from("<iI", d, i); i += 8
        if k == 0: break
        if k == 5: strt = a(v)
        if k == 1: t.append(v)
    return [d[strt + v:d.index(b"\0", strt + v)].decode() for v in t]
libs = {}
todos = []
for base in ("/system", "/vendor"):
    for dp, dn, fn in os.walk(R + base):
        for f in fn:
            p = os.path.join(dp, f); q = p[len(R):]
            if base == "/system": todos.append(q)
            if "/lib/" in q and f.endswith(".so"): libs.setdefault(f, []).append(q)
BIN = """adbd healthd logd logcat logwrapper servicemanager hwservicemanager vndservicemanager vold vdc vold_prepare_subdirs
 lmkd sh toybox toolbox linker linker_asan secilc insmod e2fsck fsck.f2fs fsck_msdos make_f2fs mke2fs resize2fs tune2fs sload_f2fs
 e2fsdroid sgdisk blkid tzdatacheck tombstoned crash_dump32 update_verifier lector-arranque.sh awk grep blank_screen
 vndk-detect rw-system.sh phh-on-boot.sh phh-securize.sh resetprop reboot start stop getevent newfs_msdos mkfs.f2fs""".split()
q = ["/system/bin/" + b for b in BIN] + [p[len(R):] for p in glob.glob(R + "/vendor/bin/*")]
q += libs.get("libnetd_client.so", [])
# lo que usan ahora mismo los procesos
for m in glob.glob("/proc/[0-9]*/maps"):
    try:
        for l in open(m):
            c = l.split()
            if len(c) > 5 and c[5].startswith("/system/"): q.append(c[5])
    except OSError: pass
queda, falta = set(), set()
while q:
    p = q.pop()
    if p in queda or not os.path.lexists(R + p): continue
    queda.add(p)
    if os.path.islink(R + p):
        t = os.readlink(R + p); q.append(t if t[0] == "/" else os.path.normpath(os.path.join(os.path.dirname(p), t))); continue
    if not os.path.isfile(R + p): continue
    if lee(R + p)[:2] == b"#!": # guion: lo que nombra
        q += ["/system/bin/" + w for w in set(re.findall(r"[\w.-]+", lee(R + p).decode("utf-8", "replace")))]
    for l in necesita(R + p) or []:
        if l in libs: q += libs[l]
        else: falta.add((p, l))
borra = []
for p in todos:
    if p in queda or p.startswith(("/system/etc/", "/system/usr/share/zoneinfo/")): continue
    if not p.startswith(("/system/bin/", "/system/lib/", "/system/xbin/", "/system/usr/")): continue
    if os.path.islink(R + p):
        t = os.readlink(R + p); t = t if t[0] == "/" else os.path.normpath(os.path.join(os.path.dirname(p), t))
        if t in queda: continue
    borra.append(p)
tam = lambda s: sum(os.lstat(R + p).st_size for p in s) // 1048576
sys.stderr.write("queda %d (%d MB en /system), borra %d (%d MB), sin resolver: %s\n" % (len(queda), tam([p for p in queda if p.startswith("/system")]), len(borra), tam(borra), sorted(falta)))
print("\n".join(sorted(borra)))
