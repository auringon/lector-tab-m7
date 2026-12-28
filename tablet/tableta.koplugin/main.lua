local ButtonDialog = require("ui/widget/buttondialog")
local ConfirmBox = require("ui/widget/confirmbox")
local Device = require("device")
local Event = require("ui/event")
local InfoMessage = require("ui/widget/infomessage")
local UIManager = require("ui/uimanager")
local WidgetContainer = require("ui/widget/container/widgetcontainer")
local logger = require("logger")
local Screen = Device.screen

local Tableta = WidgetContainer:extend{ name = "tableta" }
local hint_key = "tableta_aviso_centro_mostrado"

local function try(action, ...)
    local ok, err = pcall(action, ...)
    if not ok then
        logger.err("tableta:", err)
    end
    return ok
end

function Tableta:onReaderReady()
    if not Device:isTouchDevice() then return end
    try(function()
        local ui = self.ui
        local id = "tableta_centro"
        local before_center = {}
        for _, other in ipairs{
            "tap_link", "readerhighlight_tap_select_mode", "readerhighlight_tap", "readerfooter_tap",
            "readermenu_tap", "readermenu_ext_tap", "readerconfigmenu_tap", "readerconfigmenu_ext_tap",
        } do
            if ui:checkRegisterTouchZone(other) then
                before_center[#before_center + 1] = other
            end
        end
        -- El grafo permite declarar también qué zonas deben ejecutarse antes del centro.
        ui.touch_zone_dg:addNode(id, before_center)
        ui:registerTouchZones{{
            id = id,
            ges = "tap",
            screen_zone = { ratio_x = 0.25, ratio_y = 0.25, ratio_w = 0.5, ratio_h = 0.5 },
            overrides = { "tap_forward", "tap_backward" },
            handler = function() return try(self.showMenu, self) end,
        }}

        if not G_reader_settings:isTrue(hint_key) then
            UIManager:nextTick(function()
                try(function()
                    if UIManager:isWidgetShown(ui) and not G_reader_settings:isTrue(hint_key) then
                        UIManager:show(InfoMessage:new{
                            text = "Tocá el centro para el menú y volver. Derecha: siguiente. Izquierda: anterior.",
                            timeout = 5,
                        })
                        G_reader_settings:saveSetting(hint_key, true)
                        G_reader_settings:flush()
                    end
                end)
            end)
        end
    end)
end

-- Muestra otra ventana encima y espera a que se cierre; mientras tanto KOReader no dibuja.
local function fuera(cual, despues)
    UIManager:nextTick(function()
        os.remove("/run/tableta/directo")
        os.remove("/run/tableta/ir")
        os.execute("printf x > /run/tableta/pan; /root/tableta ventana " .. cual .. " > /root/ventana.txt 2>&1")
        local f = io.open("/run/tableta/directo", "w")
        if f then f:close() end
        UIManager:setDirty("all", "full")
        if despues then try(despues) end
        local elegido = io.open("/run/tableta/abrir")
        if elegido then
            local ruta = elegido:read("*a")
            elegido:close()
            os.remove("/run/tableta/abrir")
            try(function() require("apps/reader/readerui"):showReader(ruta) end)
            return
        end
        -- la barra de abajo de esas ventanas es la misma del inicio: seguir al destino tocado
        local ir = io.open("/run/tableta/ir")
        if ir then
            local destino = ir:read("*l")
            ir:close()
            os.remove("/run/tableta/ir")
            try(function()
                local ui = require("apps/reader/readerui").instance or require("apps/filemanager/filemanager").instance
                if destino == "apagar" then return ui.tableta:showPowerMenu() end
                local motor = package.loaded["engines/sui_screen_engine"]
                if destino == "homescreen" and motor and motor.visible("hs") then return end
                ui.simpleui:_navigate(destino, ui, nil, false)
            end)
        end
    end)
end

-- Cualquier boton de WiFi (panel, menu, gestos) termina en la misma pantalla.
local function abrirWifi(cb)
    local NetworkMgr = require("ui/network/manager")
    local antes_on, antes_con = NetworkMgr:isWifiOn(), NetworkMgr:isConnected()
    local function avisar()
        local on, con = NetworkMgr:isWifiOn(), NetworkMgr:isConnected()
        NetworkMgr:queryNetworkState()
        if on ~= antes_on or con ~= antes_con then
            antes_on, antes_con = on, con
            UIManager:broadcastEvent(Event:new(con and "NetworkConnected" or "NetworkDisconnected"))
        end
    end
    require("wifi").abrir(function()
        avisar()
        if type(cb) == "function" then cb() end
        UIManager:scheduleIn(8, avisar) -- la direccion puede llegar despues de cerrar
    end)
end
Device.abrirWifi = abrirWifi
do
    local escucha = require("ui/network/networklistener")
    local function abrir() abrirWifi() return true end
    escucha.onToggleWifi, escucha.onInfoWifiOn, escucha.onInfoWifiOff = abrir, abrir, abrir
end

function Tableta:abrirWifi() abrirWifi() end
-- Abre el ultimo libro leido; KOReader lo deja en la pagina donde quedo (sidecar en docsettings).
function Tableta:continuarLeyendo()
    local ok, ReadHistory = pcall(require, "readhistory")
    local ultimo = ok and ReadHistory.hist and ReadHistory.hist[1]
    local f = ultimo and ultimo.file or G_reader_settings:readSetting("lastfile")
    if f and require("libs/libkoreader-lfs").attributes(f, "mode") == "file" then
        require("apps/reader/readerui"):showReader(f)
    else
        UIManager:show(InfoMessage:new{ text = "Todavía no abriste ningún libro.", timeout = 3 })
    end
end
function Tableta:abrirMusica() require("musica").abrir() end
function Tableta:abrirPaquetes() require("paquetes").abrir() end
function Tableta:abrirNavegador() fuera("navegador") end
function Tableta:abrirArchivos() fuera("archivos") end
function Tableta:abrirTerminal() fuera("terminal") end
function Tableta:abrirBrillo() Device:showLightDialog() end

local function showButtons(title, build)
    local rows, dialog = {}, nil
    build(function(text, action, keep_open)
        rows[#rows + 1] = {{
            text = text,
            font_size = 22,
            height = Screen:scaleBySize(30),
            callback = function()
                try(function()
                    if not keep_open then UIManager:close(dialog) end
                    if action then action() end
                end)
            end,
        }}
    end)
    dialog = ButtonDialog:new{ title = title, buttons = rows }
    UIManager:show(dialog)
end

function Tableta:showMenu()
    local ui = self.ui
    showButtons("Menú de la tablet", function(add)
        if self.document then
            add("◀ Biblioteca", function() ui:onHome() end)
            add("Seguir leyendo")
            add("Índice", function() ui.toc:onShowToc() end)
            add("Ir a página", function() ui.gotopage:onShowGotoDialog() end)
            if ui.rolling then
                add("Letra más grande", function() ui.font:onChangeSize(2) end, true)
                add("Letra más chica", function() ui.font:onChangeSize(-2) end, true)
            end
        else
            add("Último libro", function() ui.menu:onOpenLastDoc() end)
        end
        add("Brillo", function() self:abrirBrillo() end)
        add("WiFi", function() self:abrirWifi() end)
        add("Música", function() self:abrirMusica() end)
        if not self.document then
            add("Internet", function() self:abrirNavegador() end)
            add("Archivos", function() self:abrirArchivos() end)
            add("Terminal", function() self:abrirTerminal() end)
            add("Paquetes", function() self:abrirPaquetes() end)
        end
        add("Configuración", function() ui.menu:onShowMenu() end)
        add("Pantalla y energía", function() self:showPowerMenu() end)
    end)
end

local function requestPower(command)
    Device:saveSettings()
    UIManager:flushSettings()
    local file = assert(io.open("/run/tableta/pedido", "w"))
    local written, write_error = file:write(command, "\n")
    local closed, close_error = file:close()
    assert(written, write_error)
    assert(closed, close_error)
end

function Tableta:showPowerMenu()
    showButtons("Pantalla y energía", function(add)
        local function addPower(label, command)
            add(label, function()
                UIManager:show(ConfirmBox:new{
                    text = "¿Querés " .. label:sub(1, 1):lower() .. label:sub(2) .. "?",
                    ok_text = "Confirmar",
                    cancel_text = "Cancelar",
                    ok_callback = function()
                        if not try(requestPower, command) then
                            try(function()
                                UIManager:show(InfoMessage:new{ text = "No se pudo completar la acción." })
                            end)
                        end
                    end,
                })
            end)
        end
        addPower("Apagar tablet", "apagar")
        addPower("Reiniciar tablet", "reiniciar")
        add("Volver", function() self:showMenu() end)
    end)
end

return Tableta
