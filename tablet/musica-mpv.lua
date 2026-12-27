-- Corre dentro de mpv: enciende el ampli, avisa que suena y guarda por donde va, este o no abierta la pantalla de Musica.
local FLAG, EST = "/tmp/sonando", "/root/.musica-estado"
local suena, espera, saltar, azar = false, nil, nil, "0"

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
mp.register_event("shutdown", function() guardar(); sonido(false) end)

-- tocar <numero desde 0> <segundos> <azar 0|1>: carga /tmp/musica.m3u y arranca ahi
mp.register_script_message("tocar", function(n, pos, a)
    azar = a or "0"
    saltar = tonumber(pos) or 0
    mp.commandv("loadlist", "/tmp/musica.m3u", "replace")
    mp.set_property_number("playlist-pos", tonumber(n) or 0)
    mp.set_property_bool("pause", false)
end)
mp.register_event("file-loaded", function()
    if saltar and saltar > 1 then mp.commandv("seek", saltar, "absolute") end
    saltar = nil; guardar()
end)
