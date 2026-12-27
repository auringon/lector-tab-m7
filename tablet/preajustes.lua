-- start_with queda en el inicio (que tiene "Leyendo actualmente" y la accion "Continuar", ambos abren en la ultima pagina).
-- Una sola vez: deja KOReader y SimpleUI con el inicio de la tablet. Se corre desde la carpeta de KOReader.
require("setupkoenv")
local LuaSettings = require("luasettings")
local C = "/root/.config/koreader/"
local s = LuaSettings:open(C .. "settings.reader.lua")
for k, v in pairs{ start_with = "homescreen_simpleui", lock_home_folder = true, home_dir = "/root/libros",
    color_rendering = false, document_metadata_folder = "dir", flash_ui = false, language = "es", quickstart_shown_version = 202607010000 } do s:saveSetting(k, v) end
if (s:readSetting("lastfile") or ""):find("/help/", 1, true) then s:delSetting("lastfile"); s:delSetting("lastdir") end
s:flush()
os.execute("mkdir -p " .. C .. "settings/simpleui")
local u = LuaSettings:open(C .. "settings/simpleui/sui_settings.lua")
local H, Q = "simpleui_hs_", "quick_actions_row_000001"
local function accion(n, label, icon, method)
    u:saveSetting("simpleui_qa_custom_qa_" .. n, { label = label, icon = icon, plugin_key = "tableta", plugin_method = method })
end
accion(1, "WiFi", "nerd:ECA8", "abrirWifi")
accion(2, "Brillo", "nerd:ECA7", "abrirBrillo")
accion(3, "Internet", "nerd:F422", "abrirNavegador")
accion(4, "Archivos", "nerd:E94A", "abrirArchivos")
accion(5, "Apagar", "nerd:EB24", "showPowerMenu")
accion(6, "Música", "nerd:EA86", "abrirMusica")
accion(7, "Paquetes", "nerd:EAD6", "abrirPaquetes")
accion(8, "Terminal", "nerd:F489", "abrirTerminal")
accion(9, "Continuar", "nerd:F02D", "continuarLeyendo")
for k, v in pairs{
    simpleui_onboarding_done = true, simpleui_updater_auto_check = false,
    simpleui_qa_list = { "custom_qa_1", "custom_qa_2", "custom_qa_3", "custom_qa_4", "custom_qa_5", "custom_qa_6", "custom_qa_7", "custom_qa_8", "custom_qa_9" },
    simpleui_bar_tabs = { "homescreen", "home", "history", "custom_qa_5" }, simpleui_bar_mode = "both",
    simpleui_qa_row_instances = { Q },
    [H .. "module_order"] = { "clock", "currently", Q, "recent" },
    [H .. "clock_enabled"] = true, [H .. "currently_enabled"] = true, [H .. "recent_enabled"] = true,
    [H .. Q .. "_enabled"] = true, [H .. "qa_" .. Q .. "_items"] = { "custom_qa_9", "custom_qa_1", "custom_qa_2", "custom_qa_3", "custom_qa_4", "custom_qa_6", "custom_qa_7", "custom_qa_8" },
    [H .. "qa_" .. Q .. "_labels"] = true,
} do u:saveSetting(k, v) end
u:flush()
assert(io.open(C .. ".tablet-5", "w")):close()
