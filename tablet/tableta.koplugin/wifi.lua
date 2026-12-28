-- Pantalla de WiFi. Habla con wpa_supplicant por su socket: ni procesos extra ni claves en la linea de ordenes.
local ffi = require("ffi")
local ConfirmBox = require("ui/widget/confirmbox")
local InputDialog = require("ui/widget/inputdialog")
local UIManager = require("ui/uimanager")
local P = require("piezas")
local aviso = P.aviso

-- ------------------------------------------------------------------ red

pcall(ffi.cdef, [[
struct tab_un { unsigned short familia; char ruta[108]; };
struct tab_tv { long s; long us; };
int tab_socket(int, int, int) __asm__("socket");
int tab_bind(int, const void *, unsigned int) __asm__("bind");
int tab_connect(int, const void *, unsigned int) __asm__("connect");
long tab_send(int, const void *, unsigned long, int) __asm__("send");
long tab_recv(int, void *, unsigned long, int) __asm__("recv");
int tab_opt(int, int, int, const void *, unsigned int) __asm__("setsockopt");
int tab_close(int) __asm__("close");
]])
local C = ffi.C
local BUF = 32768
local buf

local function direccion(ruta)
    local d = ffi.new("struct tab_un")
    d.familia = 1
    ffi.copy(d.ruta, ruta)
    return d, ffi.sizeof(d)
end

-- Manda una orden y devuelve la respuesta, o nil si la red esta apagada.
local function wpa(orden)
    local propio = "/run/tableta/tableta-wifi"
    os.remove(propio)
    local s = C.tab_socket(1, 2, 0)
    if s < 0 then return nil end
    local tv = ffi.new("struct tab_tv", { 1, 0 })
    C.tab_opt(s, 1, 20, tv, ffi.sizeof(tv))
    local r
    local a, na = direccion(propio)
    local b, nb = direccion("/run/wpa/wlan0")
    if C.tab_bind(s, a, na) == 0 and C.tab_connect(s, b, nb) == 0 and C.tab_send(s, orden, #orden, 0) == #orden then
        buf = buf or ffi.new("char[?]", BUF)
        local n = tonumber(C.tab_recv(s, buf, BUF, 0))
        if n and n >= 0 then r = ffi.string(buf, n) end
    end
    C.tab_close(s)
    os.remove(propio)
    return r
end

local function decodificar(s)
    s = s:gsub("\\(.)(%x?%x?)", function(c, h)
        if c == "x" and #h == 2 then return string.char(tonumber(h, 16)) end
        return (({ n = "\n", r = "\r", t = "\t", e = "\27" })[c] or c) .. h
    end)
    return s
end

local function visible(s)
    return (require("util").fixUtf8(s, "?"):gsub("%c", " "))
end

local function estado()
    local r = wpa("STATUS")
    if not r then return nil end
    local e = {}
    for k, v in r:gmatch("([%w_]+)=([^\n]*)") do e[k] = v end
    return { fase = e.wpa_state, ssid = e.ssid and decodificar(e.ssid), ip = e.ip_address }
end

local function guardadas()
    local g = {}
    for linea in (wpa("LIST_NETWORKS") or ""):gmatch("[^\n]+") do
        local id, ssid, _, marcas = linea:match("^(%d+)\t([^\t]*)\t([^\t]*)\t?(.*)$")
        if id then g[decodificar(ssid)] = { id = id, marcas = marcas } end
    end
    return g
end

local function nivel(dbm) return dbm > -55 and 4 or dbm > -67 and 3 or dbm > -78 and 2 or 1 end

local function redes(e, g)
    local por = {}
    for linea in (wpa("SCAN_RESULTS") or ""):gmatch("[^\n]+") do
        local dbm, marcas, ssid = linea:match("^%x+:%S+\t%d+\t(%-?%d+)\t([^\t]*)\t(.+)$")
        if ssid then
            ssid, dbm = decodificar(ssid), tonumber(dbm)
            if not ssid:find("^%z*$") and not ssid:find("^NVRAM WARNING")
                and (not por[ssid] or por[ssid].dbm < dbm) then
                por[ssid] = { ssid = ssid, dbm = dbm, marcas = marcas }
            end
        end
    end
    if e.ssid and e.fase == "COMPLETED" and not por[e.ssid] then
        por[e.ssid] = { ssid = e.ssid, dbm = -60, marcas = "" }
    end
    local lista = {}
    for _, r in pairs(por) do
        r.nivel, r.guardada = nivel(r.dbm), g[r.ssid]
        r.conectada = e.fase == "COMPLETED" and r.ssid == e.ssid
        r.clave = r.marcas:find("WPA") or r.marcas:find("RSN") or r.marcas:find("SAE") or r.marcas:find("WEP")
        lista[#lista + 1] = r
    end
    table.sort(lista, function(a, b)
        if a.conectada ~= b.conectada then return a.conectada end
        if a.nivel ~= b.nivel then return a.nivel > b.nivel end
        return a.ssid < b.ssid
    end)
    return lista
end

-- ------------------------------------------------------------------ pantalla

local Wifi = P.Pantalla:extend{ title = "WiFi" }

function Wifi:leer()
    self.estado = estado()
    self.guardadas = self.estado and guardadas() or {}
    self.lista = self.estado and redes(self.estado, self.guardadas) or {}
end

function Wifi:onShow()
    if self.estado then wpa("SCAN") end
    return P.Pantalla.onShow(self)
end

function Wifi:al_latir()
    if self.espera_red then
        self.espera_red = self.espera_red - 1
        if self.espera_red <= 0 or (self.estado ~= nil) == self.quiere then self.espera_red = nil end
    end
    if self.estado and self.tic % 5 == 1 and not self.intento then wpa("SCAN") end
    if self.intento then self:avanzar() end
end

function Wifi:encendido()
    if self.espera_red then return self.quiere end
    return self.estado ~= nil
end

function Wifi:detalle()
    local e = self.estado
    if self.espera_red then return self.quiere and "Encendiendo…" or "Apagando…" end
    if not e then return "Tocá para encenderlo" end
    if self.intento then return "Conectando a " .. visible(self.intento.ssid) .. "…" end
    if e.fase == "COMPLETED" then
        return (e.ip and "Conectado a " or "Buscando dirección en ") .. visible(e.ssid or "")
    end
    if e.fase == "ASSOCIATING" or e.fase == "ASSOCIATED" or e.fase == "4WAY_HANDSHAKE" or e.fase == "AUTHENTICATING" then
        return "Conectando…"
    end
    return #self.lista > 0 and "Tocá una red para conectarte" or "Buscando redes…"
end

function Wifi:huella()
    local h = { tostring(self:encendido()), self:detalle() }
    for _, r in ipairs(self.lista) do
        h[#h + 1] = table.concat({ r.ssid, r.nivel, tostring(r.conectada), tostring(r.guardada ~= nil) }, "|")
    end
    return table.concat(h, "\n")
end

function Wifi:llenar(col, ancho, alto)
    local si = self:encendido()
    col[#col + 1] = P.tarjeta(ancho, nil, si and "WiFi encendido" or "WiFi apagado", self:detalle(),
        P.interruptor(si), true, function() self:alternar() end)
    if not si or #self.lista == 0 then return end
    self:listar(col, ancho, alto - P.ALTO, "Redes disponibles", self.lista, function(r)
        local sub = r.conectada and "Conectada" or r.guardada and "Guardada" or r.clave and "Con clave" or "Abierta"
        return P.tarjeta(ancho, P.barras(r.nivel), visible(r.ssid), sub, r.conectada and P.tilde() or nil,
            r.conectada, function() self:elegir(r) end)
    end)
end

function Wifi:alternar()
    if self.espera_red then return end
    self.quiere = self.estado == nil
    self.espera_red, self.intento, self.pagina = 8, nil, 1
    os.execute("sh /root/red.sh " .. (self.quiere and "si" or "no") .. " > /root/red.txt 2>&1 &")
    self:armar()
end

function Wifi:elegir(r)
    if self.intento or self.espera_red then return end
    if r.guardada then
        local caja
        caja = ConfirmBox:new{
            text = visible(r.ssid) .. (r.conectada and "\n\nEstás conectado a esta red." or "\n\nRed guardada."),
            cancel_text = "Volver",
            ok_text = r.conectada and "Olvidar" or "Conectar",
            ok_callback = function() if r.conectada then self:olvidar(r) else self:conectar(r) end end,
            other_buttons = not r.conectada and { { { text = "Olvidar", callback = function() self:olvidar(r) end } } } or nil,
        }
        UIManager:show(caja)
    elseif r.marcas:find("WEP") or r.marcas:find("EAP") and not r.marcas:find("PSK") then
        aviso("Ese tipo de red no está soportado")
    elseif r.marcas:find("SAE") and not r.marcas:find("PSK") then
        aviso("Esa red exige WPA3 y la tablet no lo soporta")
    elseif r.clave then
        self:pedirClave(r)
    else
        self:conectar(r)
    end
end

function Wifi:olvidar(r)
    wpa("REMOVE_NETWORK " .. r.guardada.id)
    wpa("SAVE_CONFIG")
    self:leer()
    self:armar()
end

function Wifi:pedirClave(r, motivo)
    local dialogo
    local function conectar()
        local clave = dialogo:getInputText()
        if #clave < 8 or #clave > 63 then return aviso("La clave tiene entre 8 y 63 caracteres") end
        UIManager:close(dialogo)
        self:conectar(r, clave)
    end
    dialogo = InputDialog:new{
        title = "Clave de " .. visible(r.ssid),
        description = motivo,
        input_hint = "Clave del WiFi",
        text_type = "password",
        buttons = { {
            { text = "Volver", id = "close", callback = function() UIManager:close(dialogo) end },
            { text = "Conectar", is_enter_default = true, callback = conectar },
        } },
    }
    UIManager:show(dialogo)
    dialogo:onShowKeyboard()
end

function Wifi:conectar(r, clave)
    local id, nueva = r.guardada and r.guardada.id, false
    if not id then
        id, nueva = (wpa("ADD_NETWORK") or ""):match("^(%d+)"), true
        if not id then return aviso("No se pudo conectar") end
        local hex = r.ssid:gsub(".", function(c) return string.format("%02x", c:byte()) end)
        local a = wpa("SET_NETWORK " .. id .. " ssid " .. hex)
        local b = wpa("SET_NETWORK " .. id .. (clave and ' psk "' .. clave .. '"' or " key_mgmt NONE"))
        if not (a and a:find("^OK") and b and b:find("^OK")) then
            wpa("REMOVE_NETWORK " .. id)
            return aviso("No se pudo usar esa clave")
        end
    end
    wpa("SELECT_NETWORK " .. id)
    self.intento = { ssid = r.ssid, id = id, nueva = nueva, red = r, n = 0 }
    self:armar()
end

function Wifi:avanzar()
    local t, e = self.intento, self.estado
    if not e then self.intento = nil return end
    t.n = t.n + 1
    if e.fase == "COMPLETED" and e.ssid == t.ssid and (e.ip or t.n > 10) then
        self.intento = nil
        wpa("ENABLE_NETWORK all")
        wpa("SAVE_CONFIG")
        if not e.ip then aviso("Conectó, pero el router no dio dirección") end
        return
    end
    local g = self.guardadas[t.ssid]
    if g and g.marcas:find("TEMP%-DISABLED", 1) or t.n > 14 then
        self.intento = nil
        if t.nueva then wpa("REMOVE_NETWORK " .. t.id) end
        wpa("ENABLE_NETWORK all")
        self:leer()
        if t.nueva and t.red.clave then
            self:pedirClave(t.red, "No conectó: revisá la clave.")
        else
            aviso("No se pudo conectar")
        end
    end
end

function Wifi:al_salir()
    if self.intento then
        -- cerrar a mitad de camino: no dejar una red a medio probar ni las demas apagadas
        local e = self.estado
        if self.intento.nueva and not (e and e.fase == "COMPLETED" and e.ssid == self.intento.ssid) then
            wpa("REMOVE_NETWORK " .. self.intento.id)
        end
        wpa("ENABLE_NETWORK all")
        wpa("SAVE_CONFIG")
    end
    if self.al_cerrar then self.al_cerrar() end
end

local M = {}
function M.abrir(al_cerrar)
    if M.abierta and not M.abierta.cerrada then return end
    M.abierta = Wifi:new{ al_cerrar = al_cerrar }
    UIManager:show(M.abierta)
end
return M
