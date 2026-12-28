-- Pantalla de musica. El motor es mpv (musica.sh) y se controla por su socket IPC: sin procesos por latido.
-- Cerrar la pantalla no detiene la musica.
local ffi = require("ffi")
local Blitbuffer = require("ffi/blitbuffer")
local CenterContainer = require("ui/widget/container/centercontainer")
local Font = require("ui/font")
local Geom = require("ui/geometry")
local HorizontalGroup = require("ui/widget/horizontalgroup")
local HorizontalSpan = require("ui/widget/horizontalspan")
local UIManager = require("ui/uimanager")
local VerticalGroup = require("ui/widget/verticalgroup")
local VerticalSpan = require("ui/widget/verticalspan")
local Backdrop = require("infra/sui_backdrop")
local Style = require("features/sui_style")
local P = require("piezas")

local px = P.px
local SOCK = "/run/tableta/musica.sock"
local M3U = "/run/tableta/musica.m3u"
local TOPE = 100
local EST = "/root/.musica-estado"
local BIB = "/root/libros"
local POS = "/root/.config/koreader/musica-posiciones.tsv" -- lo escribe musica-mpv.lua
local EXT = { mp3 = true, m4a = true, aac = true, ogg = true, oga = true, opus = true, flac = true, wav = true }
local MODOS = { no = "No repetir", todo = "Repetir todo", uno = "Repetir uno" }

pcall(ffi.cdef, [[
struct mus_un { unsigned short familia; char ruta[108]; };
struct mus_tv { long s; long us; };
int mus_socket(int, int, int) __asm__("socket");
int mus_connect(int, const void *, unsigned int) __asm__("connect");
long mus_send(int, const void *, unsigned long, int) __asm__("send");
long mus_recv(int, void *, unsigned long, int) __asm__("recv");
int mus_opt(int, int, int, const void *, unsigned int) __asm__("setsockopt");
int mus_close(int) __asm__("close");
]])
local C = ffi.C
local BUF = 16384
local buf

-- Una orden a mpv por el socket. Devuelve la linea de respuesta o nil si no hay mpv.
local function ipc(orden)
    local s = C.mus_socket(1, 1, 0)
    if s < 0 then return nil end
    local tv = ffi.new("struct mus_tv", { 0, 150000 })
    C.mus_opt(s, 1, 20, tv, ffi.sizeof(tv))
    C.mus_opt(s, 1, 21, tv, ffi.sizeof(tv))
    local d = ffi.new("struct mus_un")
    d.familia = 1
    ffi.copy(d.ruta, SOCK)
    local r
    if C.mus_connect(s, d, ffi.sizeof(d)) == 0 and C.mus_send(s, orden .. "\n", #orden + 1, 0) > 0 then
        buf = buf or ffi.new("char[?]", BUF)
        -- mpv manda avisos mezclados: la respuesta es la linea con request_id
        local todo = ""
        for _ = 1, 8 do
            local n = tonumber(C.mus_recv(s, buf, BUF, 0))
            if not n or n <= 0 then break end
            todo = todo .. ffi.string(buf, n)
            r = todo:match('[^\n]*"request_id"[^\n]*\n')
            if r then break end
        end
    end
    C.mus_close(s)
    return r
end

local function jstr(s)
    return '"' .. (s:gsub('[\\"]', "\\%0")) .. '"'
end

local function prop(nombre)
    local r = ipc('{"command":["get_property",' .. jstr(nombre) .. ']}')
    if not r then return nil end
    return r:match('"data":"(.-)"') or r:match('"data":%s*([^,}]+)')
end

local function etiqueta(r, clave)
    if not r then return nil end
    local _, j = r:lower():find('"' .. clave .. '":"', 1, true)
    if not j then return nil end
    local fin = r:find('"', j + 1, true)
    return fin and r:sub(j + 1, fin - 1) or nil
end

local function tiempo(s)
    s = math.floor(s or 0)
    return string.format("%d:%02d", math.floor(s / 60), s % 60)
end

-- Segundos guardados por ruta (solo si el archivo sigue igual: tamano y mtime).
local function posiciones()
    local lfs = require("libs/libkoreader-lfs")
    local t = {}
    local f = io.open(POS, "r")
    if not f then return t end
    for l in f:lines() do
        local r, tam, mt, s = l:match("^([^\t]+)\t(%d+)\t(%d+)\t([%d.]+)")
        if r then
            local a = lfs.attributes(r)
            if a and tostring(a.size) == tam and tostring(a.modification) == mt then t[r] = tonumber(s) end
        end
    end
    f:close()
    return t
end

local function escanear()
    local lista = {}
    local p = io.popen("find " .. BIB .. " -type f 2>/dev/null")
    if p then
        for linea in p:lines() do
            local ext = linea:match("%.([^./]+)$")
            if ext and EXT[ext:lower()] then
                local carpeta = linea:match("^" .. BIB .. "/(.*)/[^/]*$") or ""
                local nombre = (linea:match("([^/]+)$"):gsub("%.[^.]*$", ""))
                lista[#lista + 1] = { ruta = linea, nombre = nombre, carpeta = carpeta }
            end
        end
        p:close()
    end
    table.sort(lista, function(a, b)
        local ma = a.carpeta == "Musica" or a.carpeta:sub(1, 7) == "Musica/"
        local mb = b.carpeta == "Musica" or b.carpeta:sub(1, 7) == "Musica/"
        if ma ~= mb then return ma end
        return a.ruta:lower() < b.ruta:lower()
    end)
    return lista
end

local function barra(ancho, frac)
    return P.Dibujo:new{ w = ancho, h = px(10), pintar = function(bb, x, y, w, h)
        bb:paintRect(x, y, w, h, Blitbuffer.COLOR_LIGHT_GRAY)
        bb:paintRect(x, y, math.floor(w * math.max(0, math.min(1, frac))), h, Blitbuffer.COLOR_BLACK)
    end }
end

local function boton(codigo, tam, ancho, accion)
    return P.Tocable:new{ accion = accion,
        CenterContainer:new{ dimen = Geom:new{ w = ancho, h = px(56) }, P.icono(codigo, tam) } }
end

local function texto_boton(t, ancho, accion)
    return P.Tocable:new{ accion = accion,
        CenterContainer:new{ dimen = Geom:new{ w = ancho, h = px(56) }, P.texto(t, 14, true, nil, ancho) } }
end

local Musica = P.Pantalla:extend{ title = "Música", cada = 1 }

function Musica:init()
    self.lista = escanear()
    self.orden = {}
    self.rep, self.shuf, self.pos, self.dur, self.pausa, self.vol = "todo", false, 0, 0, true, 50
    self.cargado = false
    self.guard = posiciones()
    self.intentos = 0
    self.nulos = 0
    self:armar_orden()
    if self:vivo() and prop("idle-active") == "false" then
        self.cargado = true
        self:restaurar()
        self.pendiente = nil
        self.pausa = prop("pause") == "true"
        local ruta = prop("path")
        for i, t in ipairs(self.lista) do if t.ruta == ruta then self.cur = i end end
    end
    if not self.cargado then self:restaurar() end
    P.Pantalla.init(self)
    -- botones de volumen (parche.lua los manda como RPgBack/RPgFwd): solo dentro de esta pantalla
    self.key_events.MusVolArriba = { { "RPgBack" } }
    self.key_events.MusVolAbajo = { { "RPgFwd" } }
end

function Musica:onMusVolArriba() self:ajustar_volumen(10) return true end
function Musica:onMusVolAbajo() self:ajustar_volumen(-10) return true end

-- Vuelve a la pista guardada, en pausa y en el mismo punto.
function Musica:restaurar()
    local f = io.open(EST, "r")
    if not f then return end
    local ruta, pos, rep, shuf = f:read("*l"), f:read("*l"), f:read("*l"), f:read("*l")
    f:close()
    for i, t in ipairs(self.lista) do
        if t.ruta == ruta then
            self.cur, self.pos, self.pendiente = i, self.guard[ruta] or tonumber(pos) or 0, true
        end
    end
    if MODOS[rep] then self.rep = rep end
    self.shuf = shuf == "1"
    self:armar_orden()
end

-- Con mpv andando guarda musica-mpv.lua
function Musica:guardar()
    local t = self.lista[self.cur]
    if not t or self.cargado then return end
    local f = io.open(EST, "w")
    if f then
        f:write(t.ruta, "\n", math.floor(self.pos or 0), "\n", self.rep, "\n", self.shuf and "1" or "0", "\n")
        f:close()
    end
end

function Musica:armar_orden()
    local o = {}
    for i = 1, #self.lista do o[i] = i end
    if self.shuf then
        for i = #o, 2, -1 do local j = math.random(i); o[i], o[j] = o[j], o[i] end
    end
    self.orden = o
end

function Musica:vivo()
    return ipc('{"command":["get_property","idle-active"]}') ~= nil
end

function Musica:repetir()
    ipc('{"command":["set_property","loop-file",' .. (self.rep == "uno" and '"inf"' or '"no"') .. ']}')
    ipc('{"command":["set_property","loop-playlist",' .. (self.rep == "todo" and '"inf"' or '"no"') .. ']}')
end

function Musica:cargar(i, pos, intento)
    if self:vivo() then
        local lugar = 1
        local f = io.open(M3U, "w")
        if not f then return end
        for k, v in ipairs(self.orden) do
            f:write(self.lista[v].ruta, "\n")
            if v == i then lugar = k end
        end
        f:close()
        self:repetir()
        ipc('{"command":["set_property","volume",' .. self.vol .. ']}')
        ipc('{"command":["script-message","tocar","' .. (lugar - 1) .. '","' .. math.floor(pos or 0) .. '","' .. (self.shuf and 1 or 0) .. '"]}')
        self.cargado, self.pausa, self.pendiente, self.nulos = true, false, nil, 0
        self.cur, self.pos, self.meta_de = i, (pos or 0) < 0 and (self.guard[self.lista[i].ruta] or 0) or pos or 0, nil
    elseif (intento or 0) < 12 then
        UIManager:scheduleIn(0.4, function() self:cargar(i, pos, (intento or 0) + 1) end)
    else
        P.aviso("No se pudo iniciar el reproductor")
    end
end

function Musica:reproducir(i, pos)
    if not self.lista[i] then return end
    self.cur = i
    if not self:vivo() then os.execute("sh /root/musica.sh start") end
    self:cargar(i, pos, 0)
end

function Musica:alternar()
    if not self.cur then
        if #self.orden > 0 then self:reproducir(self.orden[1], 0) end
        return
    end
    if self.cargado and self:vivo() then
        local pausado = prop("pause") == "true"
        ipc('{"command":["set_property","pause",' .. tostring(not pausado) .. ']}')
        self.pausa = not pausado
    else
        self:reproducir(self.cur, -1) -- retoma donde quedo (mpv lo resuelve) o desde 0
    end
end

function Musica:saltar(d)
    local n = #self.orden
    if n == 0 then return end
    local p = 1
    for k, v in ipairs(self.orden) do if v == self.cur then p = k break end end
    self:reproducir(self.orden[(p - 1 + d) % n + 1], -1)
end

function Musica:anterior()
    if self.pos > 3 and self.cur then self:reproducir(self.cur, 0) else self:saltar(-1) end
end

function Musica:siguiente() self:saltar(1) end

function Musica:ajustar_volumen(d)
    self.vol = math.max(0, math.min(TOPE, (self.vol or 50) + d))
    ipc('{"command":["set_property","volume",' .. self.vol .. ']}')
end

function Musica:cambiar_repeticion()
    self.rep = self.rep == "no" and "todo" or (self.rep == "todo" and "uno" or "no")
    self:repetir()
    self:guardar()
    self:armar()
end

function Musica:cambiar_orden_aleatorio()
    self.shuf = not self.shuf
    self:armar_orden()
    if self.cargado and not self.pausa then self:reproducir(self.cur, self.pos) else self.cargado = false; self:guardar() end
    self:armar()
end

function Musica:leer()
    if not self.cargado then return end
    local tp = prop("time-pos")
    if not tp or tp == "null" then
        self.nulos = self.nulos + 1
        if self.nulos >= 4 then self.cargado, self.pausa, self.pos = false, true, 0 end
        return
    end
    self.nulos = 0
    self.n_leer = (self.n_leer or 0) + 1
    if self.n_leer % 5 == 0 then self.guard = posiciones() end
    self.pos = tonumber(tp) or self.pos
    self.dur = tonumber(prop("duration")) or self.dur
    self.pausa = prop("pause") == "true"
    self.vol = tonumber(prop("volume")) or self.vol
    local ruta = prop("path") -- mpv pasa solo al tema siguiente
    for i, t in ipairs(self.lista) do if t.ruta == ruta then self.cur = i break end end
    if self.meta_de ~= self.cur then
        self.meta_de = self.cur
        local r = ipc('{"command":["get_property","metadata"]}')
        self.meta = { titulo = etiqueta(r, "title"), artista = etiqueta(r, "artist") }
    end
end

function Musica:al_salir()
    self:guardar()
end

function Musica:huella()
    local t = self.lista[self.cur or 0]
    return table.concat({ tostring(self.cur), tostring(self.pausa), tostring(self.rep), tostring(self.shuf),
        tostring(self.vol), tostring(#self.lista), tostring(self.cargado), tostring(self.guard[t and t.ruta or ""]),
        tostring(math.floor((self.pos or 0) / 2)), t and t.ruta or "" }, "|")
end

local function tarjeta_sonando(self, ancho)
    local t = self.lista[self.cur or 0]
    local sup = Backdrop.resolveDefault("card")
    local interior = ancho - 2 * P.PAD
    local titulo = (self.meta and self.meta.titulo) or (t and t.nombre) or "Sin pista"
    local artista = (self.meta and self.meta.artista) or (t and (t.carpeta ~= "" and t.carpeta or "Libros")) or ""
    local frac = (self.dur or 0) > 0 and (self.pos or 0) / self.dur or 0
    local col = VerticalGroup:new{ align = "center", VerticalSpan:new{ width = px(14) } }
    col[#col + 1] = P.texto(titulo, 18, true, nil, interior)
    col[#col + 1] = P.texto(artista, 12, false, P.GRIS, interior)
    col[#col + 1] = VerticalSpan:new{ width = px(10) }
    col[#col + 1] = barra(interior, frac)
    col[#col + 1] = VerticalSpan:new{ width = px(4) }
    col[#col + 1] = P.texto(tiempo(self.pos) .. ((self.dur or 0) > 0 and " / " .. tiempo(self.dur) or "") .. (self.pausa and "  · en pausa" or "") .. ((not self.cargado and t and self.guard[t.ruta]) and "  · Retomar desde " .. tiempo(self.guard[t.ruta]) or ""), 11, false, P.GRIS, interior)
    col[#col + 1] = VerticalSpan:new{ width = px(8) }
    local celda = math.floor(interior / 3)
    local fila = HorizontalGroup:new{ align = "center" }
    fila[#fila + 1] = boton(0xF048, 26, celda, function() self:anterior() end)
    fila[#fila + 1] = boton(self.pausa and 0xF04B or 0xF04C, 34, celda, function() self:alternar() end)
    fila[#fila + 1] = boton(0xF051, 26, celda, function() self:siguiente() end)
    col[#col + 1] = fila
    if not self.cargado and t and self.guard[t.ruta] then
        col[#col + 1] = texto_boton("Desde el inicio", interior, function() self:reproducir(self.cur, 0) end)
    end
    local dos = HorizontalGroup:new{ align = "center" }
    dos[#dos + 1] = boton(0xF027, 22, celda, function() self:ajustar_volumen(-10) end)
    dos[#dos + 1] = texto_boton("Volumen " .. math.floor(self.vol or 0) .. " %", celda, function() end)
    dos[#dos + 1] = boton(0xF028, 22, celda, function() self:ajustar_volumen(10) end)
    col[#col + 1] = dos
    local tres, media = HorizontalGroup:new{ align = "center" }, math.floor(interior / 2)
    tres[#tres + 1] = texto_boton("Repetir: " .. (self.rep == "todo" and "todas" or self.rep == "uno" and "una" or "no"), media, function() self:cambiar_repeticion() end)
    tres[#tres + 1] = texto_boton(self.shuf and "Aleatorio: sí" or "Aleatorio: no", media, function() self:cambiar_orden_aleatorio() end)
    col[#col + 1] = tres
    return P.Tocable:new{ accion = function() end,
        Backdrop.RoundedFrame:new{
            width = ancho, height = col:getSize().h + 2 * sup.border_sz, radius = P.RADIO,
            padding_left = P.PAD, padding_right = P.PAD, bordersize = sup.border_sz,
            background = sup.color, color = Style.COLOR.text_primary,
            CenterContainer:new{ dimen = Geom:new{ w = interior, h = col:getSize().h }, col } } }
end

function Musica:llenar(col, ancho, alto)
    if #self.lista == 0 then
        col[#col + 1] = P.tarjeta(ancho, nil, "Sin música",
            "Descargá música con Internet o copiala desde la PC a la carpeta Libros/Musica. Sirven mp3, m4a, ogg, opus, flac y wav.", nil, true)
        return
    end
    local ult = self.lista[self.cur or 0]
    if ult and not self.cargado and self.guard[ult.ruta] then
        col[#col + 1] = P.tarjeta(ancho, P.icono(0xF04B, 18), "Continuar: " .. ult.nombre,
            "Retomar desde " .. tiempo(self.guard[ult.ruta]), nil, true, function() self:reproducir(self.cur, -1) end)
        col[#col + 1] = VerticalSpan:new{ width = px(8) }
    end
    if self.cur then
        col[#col + 1] = tarjeta_sonando(self, ancho)
        col[#col + 1] = VerticalSpan:new{ width = px(8) }
    end
    local usado = 0
    for _, w in ipairs(col) do usado = usado + w:getSize().h end
    self:listar(col, ancho, alto - usado, "Canciones (" .. #self.lista .. ")", self.lista, function(t, w)
        local marca = (self.lista[self.cur or 0] == t and self.cargado and not self.pausa) and P.tilde() or nil
        local sub = t.carpeta ~= "" and t.carpeta or "Libros"
        if self.guard[t.ruta] then sub = sub .. " · Retomar desde " .. tiempo(self.guard[t.ruta]) end
        return P.tarjeta(w, P.icono(0xF001, 18), t.nombre, sub, marca, self.lista[self.cur or 0] == t,
            function() self:reproducir(self:indice(t), -1) end)
    end)
end

function Musica:indice(t)
    for i, v in ipairs(self.lista) do if v == t then return i end end
    return 1
end

local M = {}
function M.abrir()
    if M.abierta and not M.abierta.cerrada then return end
    math.randomseed(os.time())
    M.abierta = Musica:new{}
    UIManager:show(M.abierta)
end
return M
