-- Tab M7: si aparecen o desaparecen archivos (cable, navegador), la biblioteca se actualiza sola
local UIManager = require("ui/uimanager")
local lfs = require("libs/libkoreader-lfs")
local logger = require("logger")
local ruta, visto
local function mirar()
    UIManager:scheduleIn(4, mirar)
    local FileManager = package.loaded["apps/filemanager/filemanager"]
    local fm = FileManager and FileManager.instance
    local fc = fm and fm.file_chooser
    if not fc or not fc.path then return end
    local m = lfs.attributes(fc.path, "modification")
    if fc.path ~= ruta then ruta, visto = fc.path, m; return end
    if m and m ~= visto then
        visto = m
        local ok, e = pcall(fc.refreshPath, fc)
        if not ok then logger.warn("libros: no se pudo actualizar", e) end
    end
end
UIManager:scheduleIn(4, mirar)

-- el modo de la biblioteca vive en la cache de tapas: si falta, que se vuelva a elegir solo
local cache = require("datastorage"):getSettingsDir() .. "/bookinfo_cache.sqlite3"
if not lfs.attributes(cache, "mode") then G_reader_settings:delSetting("coverbrowser_initial_default_setup_done") end
