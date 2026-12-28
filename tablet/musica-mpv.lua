-- Corre dentro de mpv: enciende el ampli, avisa que suena y guarda por donde va, este o no abierta la pantalla de Musica.
local FLAG, EST = "/run/tableta/sonando", "/root/.musica-estado"
local suena, espera, saltar, azar = false, nil, nil, "0"
local destino
-- Posiciones por archivo (ruta, tamano, mtime, segundos, duracion): sobreviven a reinicios (/root persiste).
-- Mismo formato que lee tableta.koplugin/musica.lua. Se vuelve a leer del disco antes de cada cambio.
local POS = "/root/.config/koreader/musica-posiciones.tsv"
local RETROCESO, MINIMO, FINAL = 3, 5, 10
local actual, ultimo, dur, escrito = nil, 0, 0, nil

local function leer_pos()
    local t = {}
    local f = io.open(POS, "r")
    if not f then return t end
    for l in f:lines() do
        local r, tam, mt, s, d = l:match("^([^\t]+)\t(%d+)\t(%d+)\t([%d.]+)\t([%d.]*)")
        if r then t[r] = { tam = tam, mt = mt, s = tonumber(s), d = tonumber(d) or 0 } end
    end
    f:close()
    return t
end

local function escribir_pos(t)
    local f = io.open(POS .. ".n", "w")
    if not f then return end
    for r, v in pairs(t) do f:write(r, "\t", v.tam, "\t", v.mt, "\t", string.format("%.1f", v.s), "\t", string.format("%.1f", v.d), "\n") end
    f:close(); os.rename(POS .. ".n", POS)
end

-- guarda (o borra, si s es nil) la posicion de una ruta
local function poner_pos(ruta, s, d)
    if not ruta then return end
    local t = leer_pos()
    if s == nil then
        if not t[ruta] then return end
        t[ruta] = nil
    else
        local fi = require("mp.utils").file_info(ruta)
        if not fi then return end
        t[ruta] = { tam = string.format("%d", fi.size), mt = string.format("%d", fi.mtime or 0), s = s, d = d or 0 }
    end
    escribir_pos(t)
end

-- segundos guardados que siguen valiendo para este archivo (mismo tamano y mtime), o nil
local function pos_guardada(ruta)
    local v = leer_pos()[ruta]
    if not v then return nil end
    local fi = require("mp.utils").file_info(ruta)
    if not fi or string.format("%d", fi.size) ~= v.tam or string.format("%d", fi.mtime or 0) ~= v.mt then return nil end
    return v.s
end

-- guarda la posicion del tema actual; cerca del final o sin avanzar, no vale la pena
local function guardar_pos(forzar)
    if not actual then return end
    local s = ultimo
    if s < MINIMO or (dur > 0 and dur - s < FINAL) then
        if forzar then poner_pos(actual, nil) end
        return
    end
    local clave = actual .. "|" .. math.floor(s)
    if clave == escrito then return end
    escrito = clave
    poner_pos(actual, s, dur)
end

local function guardar()
    local ruta = mp.get_property("path")
    if not ruta then return end
    local rep = mp.get_property("loop-file") ~= "no" and "uno" or mp.get_property("loop-playlist") ~= "no" and "todo" or "no"
    local f = io.open(EST .. ".n", "w")
    if not f then return end
    f:write(ruta, "\n", math.floor(mp.get_property_number("time-pos", 0)), "\n", rep, "\n", azar, "\n")
    f:close(); os.rename(EST .. ".n", EST)
end

local function sonido(si)
    if si == suena then return end
    suena = si
    if si then local f = io.open(FLAG, "w"); if f then f:close() end else os.remove(FLAG) end
    os.execute("sh /root/sonido.sh " .. (si and "on" or "off"))
end

mp.observe_property("core-idle", "bool", function(_, quieto)
    if espera then espera:kill(); espera = nil end
    if quieto == false then return sonido(true) end
    -- entre un tema y otro tambien queda quieto un instante
    espera = mp.add_timeout(2, function() guardar(); sonido(false) end)
end)
mp.add_periodic_timer(15, function() if suena then guardar() end end)
mp.add_periodic_timer(5, function() if suena then guardar_pos() end end)
mp.observe_property("time-pos", "number", function(_, v) if v then ultimo = v end end)
mp.observe_property("duration", "number", function(_, v) dur = v or 0 end)
mp.observe_property("pause", "bool", function(_, p) if p then guardar_pos() end end)
mp.register_event("end-file", function(e)
    if e.reason == "eof" then poner_pos(actual, nil) else guardar_pos() end
    actual, ultimo, dur, escrito = nil, 0, 0, nil
end)
mp.register_event("shutdown", function() guardar_pos(); guardar(); sonido(false) end)

-- tocar <numero desde 0> <segundos> <azar 0|1>: carga /run/tableta/musica.m3u y arranca ahi
mp.register_script_message("tocar", function(n, pos, a)
    azar = a or "0"
    saltar = tonumber(pos) or 0
    destino = nil
    local i, f = 0, io.open("/run/tableta/musica.m3u", "r")
    if f then
        for l in f:lines() do if i == (tonumber(n) or 0) then destino = l break end i = i + 1 end
        f:close()
    end
    mp.commandv("loadlist", "/run/tableta/musica.m3u", "replace")
    mp.set_property_number("playlist-pos", tonumber(n) or 0)
    mp.set_property_bool("pause", false)
end)
mp.register_event("file-loaded", function()
    actual, ultimo, dur, escrito = mp.get_property("path"), 0, mp.get_property_number("duration", 0), nil
    -- saltar: -1 = retomar donde quedo; >1 = segundos; 0 = desde el inicio. Solo vale para el tema pedido.
    if saltar and (not destino or destino == actual) then
        local s = saltar
        if s < 0 then s = (pos_guardada(actual) or 0) - RETROCESO end
        if s > 1 then mp.commandv("seek", s, "absolute"); ultimo = s end
        if saltar == 0 then poner_pos(actual, nil) end -- "desde el inicio" olvida lo guardado
        saltar = nil
    end
    guardar()
end)
