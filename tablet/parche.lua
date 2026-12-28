-- Tab M7: agrega la clase propia a KOReader (se puede correr mas de una vez)
local d = "/opt/koreader/lib/koreader/frontend/device/sdl/"
local function r(p) local f = assert(io.open(p)); local s = f:read("*a"); f:close(); return s end
local function w(p, s) local f = assert(io.open(p, "w")); f:write(s); f:close() end
local function rep(s, a, b)
    local i, j = s:find(a, 1, true); assert(i, "no encontre: " .. a)
    return s:sub(1, i - 1) .. b .. s:sub(j + 1)
end
local s = r(d .. "device.lua")
if not s:find("KO_TABLETA_2", 1, true) then
    local o = io.open(d .. "device.lua.orig")
    if o then s = o:read("*a"); o:close() else w(d .. "device.lua.orig", s) end
    s = rep(s, "-------------- device probe ------------\n", [[
local Tableta = Device:extend{
    model = "TabM7",
    isDefaultFullscreen = yes,
    hasBattery = yes,
    hasFrontlight = yes,
    hasKeyboard = no,
    hasDPad = no,
    supportsGamepad = no,
    hasExitOptions = yes,
    canPowerOff = yes,
    canReboot = yes,
    canRestart = yes,
    hasWifiToggle = yes, -- KO_TABLETA_2
}
local function pedir(q)
    local f = io.open("/run/tableta/pedido", "w")
    if f then f:write(q, "\n"); f:close() end
end
function Tableta:powerOff() pedir("apagar") end
function Tableta:reboot() pedir("reiniciar") end
-- WiFi real de la tablet; todo lo que toca la persona abre la pantalla de WiFi (la pone tableta.koplugin)
function Tableta:initNetworkManager(NM)
    function NM:isWifiOn()
        local f = io.open("/etc/wifi/apagado")
        if f then f:close() end
        return f == nil
    end
    function NM:isConnected()
        local f = io.open("/proc/net/route")
        if not f then return false end
        local s = f:read("*a"); f:close()
        return s:find("wlan0%s+00000000%s") ~= nil
    end
    local function red(q, cb)
        os.execute("sh /root/red.sh " .. q .. " > /root/red.txt 2>&1 < /dev/null")
        if cb then cb() end
    end
    function NM:turnOnWifi(cb) red("si", cb) end
    function NM:turnOffWifi(cb) red("no", cb) end
    local function abrir(cb) if Tableta.abrirWifi then Tableta.abrirWifi(cb) end end
    local on, off = NM.enableWifi, NM.disableWifi
    function NM:enableWifi(cb, interactive)
        if interactive then return abrir(cb) end
        return on(self, cb)
    end
    function NM:disableWifi(cb, interactive)
        if interactive then return abrir(cb) end
        return off(self, cb)
    end
    function NM:toggleWifiOn(cb) abrir(cb) end
    function NM:toggleWifiOff(cb) abrir(cb) end
    function NM:promptWifi(cb) abrir(cb) end
end

-------------- device probe ------------
if os.getenv("KO_TABLETA") then return Tableta end
]])
    w(d .. "device.lua", s)
end
s = r(d .. "powerd.lua")
if not s:find("/root/.brillo", 1, true) then
    local o = io.open(d .. "powerd.lua.orig")
    if o then s = o:read("*a"); o:close() else w(d .. "powerd.lua.orig", s) end
    s = rep(s, "    return self.hw_intensity\n", [[
    if os.getenv("KO_TABLETA") then -- la luz real, por si la cambio otro
        local f = io.open("/sys/class/leds/lcd-backlight/brightness")
        local v = f and f:read("*n"); if f then f:close() end
        if v and v > 0 then self.hw_intensity = math.max(0, math.min(100, math.floor((v - 3) * 100 / 252 + 0.5))) end
    end
    return self.hw_intensity
]])
    s = rep(s, "    self:_decideFrontlightState()\n", [[
    if os.getenv("KO_TABLETA") then
        local v = tostring(math.floor(3 + self.hw_intensity * 252 / 100))
        for _, p in ipairs{"/sys/class/leds/lcd-backlight/brightness", "/root/.brillo"} do
            local f = io.open(p, "w"); if f then f:write(v); f:close() end
        end
    end
    self:_decideFrontlightState()
]])
    w(d .. "powerd.lua", s)
end
s = r(d .. "event_map_sdl2.lua")
if not s:find("volumen", 1, true) then
    w(d .. "event_map_sdl2.lua.orig", s)
    s = rep(s, "    [1073741899] =", [[
    [1073741952] = "RPgBack", -- volumen +
    [1073741953] = "RPgFwd", -- volumen -
    [1073741899] =]])
    w(d .. "event_map_sdl2.lua", s)
end
-- dibuja directo en la pantalla: por Xorg cada pagina viajaba entera por un socket
local fb = "/opt/koreader/lib/koreader/ffi/framebuffer_SDL3.lua"
s = r(fb)
if not s:find("KO_TABLETA", 1, true) then
    w(fb .. ".orig", s)
    s = rep(s, "function framebuffer:_render(bb, x, y, w, h)\n", [[
local C = ffi.C
local pantalla, aviso
if os.getenv("KO_TABLETA") then
    require("ffi/posix_h")
    local fd = C.open("/dev/fb0", bit.bor(C.O_RDWR, C.O_CLOEXEC))
    local m = C.mmap(nil, 2432 * 1024, bit.bor(C.PROT_READ, C.PROT_WRITE), C.MAP_SHARED, fd, 0)
    if fd >= 0 and tonumber(ffi.cast("intptr_t", m)) ~= -1 then pantalla = ffi.cast("uint8_t*", m) end
    aviso = C.open("/run/tableta/pan", bit.bor(C.O_RDWR, C.O_CLOEXEC, C.O_NONBLOCK))
end

function framebuffer:_render(bb, x, y, w, h)
    if pantalla and aviso >= 0 and SDL.w == 600 and SDL.h == 1024 then
        local px, py, pw, ph = bb:getPhysicalRect(x, y, w, h)
        local r = bb:viewport(x, y, w, h)
        local de, paso = ffi.cast("uint8_t*", r.data), tonumber(r.stride)
        local a = pantalla + py * 2432 + px * 4
        for i = 0, ph - 1 do ffi.copy(a + i * 2432, de + i * paso, pw * 4) end
        C.write(aviso, "x", 1)
        return
    end
]])
    w(fb, s)
end
-- la espera de SDL no llega a dormir en esta tablet (su plazo sale siempre 0): cortaba los toques y,
-- repitiendola, gastaba un tercio de un nucleo. Aca se duerme mirando la conexion con Xorg.
local ev = "/opt/koreader/lib/koreader/ffi/SDL3.lua"
s = r(ev)
if not s:find("KO_TABLETA_2", 1, true) then
    local o = io.open(ev .. ".orig")
    if o then s = o:read("*a"); o:close() else w(ev .. ".orig", s) end
    s = rep(s, "    if not SDL.SDL_WaitEventTimeout(event, timeout) then\n", [[
    local hubo = SDL.SDL_WaitEventTimeout(event, 0)
    if not hubo and timeout ~= 0 then -- KO_TABLETA_2
        if not S.xfd then
            ffi.cdef("unsigned SDL_GetWindowProperties(SDL_Window *); void *SDL_GetPointerProperty(unsigned, const char *, void *); int XConnectionNumber(void *);")
            local d = SDL.SDL_GetPointerProperty(SDL.SDL_GetWindowProperties(S.screen), "SDL.window.x11.display", nil)
            S.xfd = ffi.new("struct pollfd[1]")
            S.xfd[0].fd = d ~= nil and ffi.load("libX11.so.6").XConnectionNumber(d) or -1
            S.xfd[0].events = C.POLLIN
        end
        local t = ffi.new("struct timespec")
        local function ms()
            C.clock_gettime(C.CLOCK_MONOTONIC, t)
            return tonumber(t.tv_sec) * 1000 + tonumber(t.tv_nsec) / 1000000
        end
        local fin = ms() + timeout
        while not hubo do
            local falta = S.xfd[0].fd < 0 and 20 or 60000
            if timeout > 0 then
                falta = math.min(falta, math.ceil(fin - ms()))
                if falta <= 0 then break end
            end
            C.poll(S.xfd, 1, falta)
            hubo = SDL.SDL_WaitEventTimeout(event, 0)
        end
    end
    if not hubo then
]])
    w(ev, s)
end
-- la biblioteca con tapas en grilla, tambien si se borra la cache (ahi se guarda ese ajuste)
local cb = "/opt/koreader/lib/koreader/plugins/coverbrowser.koplugin/main.lua"
s = r(cb)
if s:find('"filemanager_display_mode", "list_image_meta"', 1, true) then
    w(cb .. ".orig", s)
    s = rep(s, '"filemanager_display_mode", "list_image_meta"', '"filemanager_display_mode", "mosaic_image"')
    w(cb, s)
end
assert(loadfile(cb))
assert(loadfile(ev))
assert(loadfile(fb))
for _, n in ipairs{"device", "powerd", "event_map_sdl2"} do assert(loadfile(d .. n .. ".lua")) end
print("parche ok")
