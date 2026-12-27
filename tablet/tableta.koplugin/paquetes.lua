local ffi = require("ffi")
local lfs = require("libs/libkoreader-lfs")
local ButtonDialog = require("ui/widget/buttondialog")
local ConfirmBox = require("ui/widget/confirmbox")
local InputDialog = require("ui/widget/inputdialog")
local TextViewer = require("ui/widget/textviewer")
local UIManager = require("ui/uimanager")
local VerticalSpan = require("ui/widget/verticalspan")
local P = require("piezas")

ffi.cdef[[
int paquetes_mkdir(const char *, unsigned int) __asm__("mkdir");
int paquetes_getpid(void) __asm__("getpid");
unsigned int paquetes_geteuid(void) __asm__("geteuid");
]]

local M, secuencia = {}, 0
local dir = "/tmp/paquetes"
local Paquetes = P.Pantalla:extend{ title = "Paquetes", cada = 1 }
local titulos = { add = "Instalar", del = "Quitar", upgrade = "Actualizar todo" }

local function nombre_valido(s)
    return s and s:match("^[A-Za-z0-9][A-Za-z0-9+_.-]*$")
end

local function lista(datos)
    local filas, nombres = {}, {}
    for nombre, detalle in (datos or ""):gmatch("([^\t\n]+)\t([^\n]*)\n") do
        if nombre_valido(nombre) then
            filas[#filas + 1] = { nombre = nombre, detalle = detalle }
            nombres[nombre] = true
        end
    end
    return filas, nombres
end

local function estado(anterior)
    local f = io.open(dir .. "/estado", "r")
    if not f then return {} end
    local id, orden, fase, paquete, dueno, resumen = f:read("*l", "*l", "*l", "*l", "*l", "*l")
    local clave = table.concat({ id or "", fase or "", resumen or "" }, "\n")
    if clave == anterior.clave then f:close(); return anterior end
    local cuerpo = fase ~= "activo" and f:read("*a") or ""
    f:close()
    return { clave = clave, id = id, orden = orden, fase = fase, paquete = paquete,
        dueno = dueno, resumen = resumen, cuerpo = cuerpo }
end

local function vivo(dueno)
    local pid, inicio = (dueno or ""):match("^(%d+)%.(%d+)$")
    local f = pid and io.open("/proc/" .. pid .. "/stat", "r")
    if not f then return false end
    local campos = (f:read("*a") or ""):match("^.*%) (.*)")
    f:close()
    local n = 0
    for campo in (campos or ""):gmatch("%S+") do
        n = n + 1
        if n == 1 and campo == "Z" then return false end
        if n == 20 then return campo == inicio end
    end
    return false
end

function Paquetes:leer()
    local anterior = self.estado or {}
    local e = estado(anterior)
    self.estado = e
    self.activo = e.fase == "activo" and vivo(e.dueno)
    if self.pedido and (e.id == self.pedido or self.activo) then self.pedido = nil end
    if self.pedido and os.time() >= self.vence then
        self.pedido = nil
        if self.popup and self.popup ~= e.id then self.popup = nil end
        self.fallo = "No se pudo iniciar la tarea. Volvé a intentar."
    end
    if not self.instalados or e ~= anterior and e.fase ~= "activo" then
        local f = io.open(dir .. "/instalados", "r")
        self.instalados, self.nombres = lista(f and f:read("*a"))
        if f then f:close() end
    end
    if e ~= anterior and e.orden == "buscar" and e.fase == "listo" then
        M.resultados = lista(e.cuerpo)
        self.buscando, self.pagina = true, 1
    end
end

function Paquetes:al_latir()
    local e = self.estado
    if self.popup == e.id and e.fase ~= "activo" and e.id then
        self.popup = nil
        self:verEstado()
    end
end

function Paquetes:iniciar(orden, paquete, consulta, plan)
    self:leer()
    if self.pedido or self.activo then return P.aviso("Ya hay una tarea en curso.") end
    if plan and self.estado.id ~= plan then return P.aviso("Volvé a revisar la operación.") end
    if paquete and not nombre_valido(paquete) then return P.aviso("El nombre del paquete no es válido.") end
    secuencia = secuencia + 1
    local id = string.format("%d-%d-%d", ffi.C.paquetes_getpid(), os.time(), secuencia)
    if consulta then
        local f = io.open(dir .. "/busqueda." .. id, "w")
        if not f then return P.aviso("No se pudo guardar la búsqueda.") end
        local ok = f:write(consulta, "\n")
        local cerrado = f:close()
        if not ok or not cerrado then return P.aviso("No se pudo guardar la búsqueda.") end
    end
    self.pedido, self.vence, self.fallo = id, os.time() + 10, nil
    if orden == "detalle" or orden:match("^plan%-") then self.popup = id end
    local args = paquete or (plan and "''" or "")
    os.execute("sh /root/paquetes.sh " .. orden .. " " .. id .. " " .. args ..
        (plan and " " .. plan or "") .. " </dev/null >/dev/null 2>&1 &")
    self:armar()
end

function Paquetes:buscar()
    local dialogo
    local function buscar()
        local texto = dialogo:getInputText():gsub("%c", " "):match("^%s*(.-)%s*$")
        if texto == "" then return P.aviso("Escribí un nombre o parte de la descripción.") end
        if #texto > 256 then return P.aviso("La búsqueda es demasiado larga.") end
        UIManager:close(dialogo)
        self:iniciar("buscar", nil, texto)
    end
    dialogo = InputDialog:new{
        title = "Buscar paquetes", input_hint = "Nombre o descripción",
        buttons = { {
            { text = "Volver", id = "close", callback = function() UIManager:close(dialogo) end },
            { text = "Buscar", is_enter_default = true, callback = buscar },
        } },
    }
    UIManager:show(dialogo)
    dialogo:onShowKeyboard()
end

function Paquetes:actualizar()
    local caja
    caja = ButtonDialog:new{ title = "Actualizaciones", buttons = {
        { { text = "Actualizar lista", callback = function()
            UIManager:close(caja)
            UIManager:show(ConfirmBox:new{
                text = "¿Querés descargar los índices de los repositorios?\n\nPaquetes que se agregan o se quitan: ninguno.\nEl tamaño de los índices depende del repositorio.",
                ok_text = "Actualizar lista", cancel_text = "Volver",
                ok_callback = function() self:iniciar("indices") end,
            })
        end } },
        { { text = "Actualizar todo", callback = function()
            UIManager:close(caja)
            self:iniciar("plan-upgrade")
        end } },
    } }
    UIManager:show(caja)
end

function Paquetes:verEstado()
    local e = self.estado
    if not e.id or e.fase == "activo" or e.orden == "buscar" and e.fase == "listo" then return end
    local visor, titulo, botones
    local function accion(texto, hacer)
        return { {
            { text = "Volver", callback = function() UIManager:close(visor) end },
            { text = texto, callback = function() UIManager:close(visor); hacer() end },
        } }
    end
    if e.fase == "plan" and e.id:match("^[0-9-]+$") then
        local op = e.orden:match("^plan%-(%a+)$")
        titulo = titulos[op]
        if titulo then
            botones = accion("Confirmar", function()
                self:iniciar("hacer-" .. op, e.paquete ~= "" and e.paquete or nil, nil, e.id)
            end)
        end
    elseif e.orden == "detalle" and e.fase == "listo" and nombre_valido(e.paquete) then
        titulo = e.paquete
        local op = self.nombres[e.paquete] and "del" or "add"
        botones = accion(titulos[op], function() self:iniciar("plan-" .. op, e.paquete) end)
    end
    visor = TextViewer:new{ title = titulo or "Resultado", buttons_table = botones,
        text = e.cuerpo ~= "" and (titulo and e.cuerpo or e.resumen .. "\n\n" .. e.cuerpo) or e.resumen }
    UIManager:show(visor)
end

function Paquetes:detalle()
    if self.pedido then return "Iniciando…" end
    if self.fallo then return self.fallo end
    local e = self.estado
    if e.fase == "activo" and not self.activo then return "La tarea se interrumpió." end
    return e.resumen or "Buscá, instalá y actualizá programas"
end

function Paquetes:huella()
    return table.concat({ self.estado.clave or "", self:detalle(), tostring(self.buscando) }, "\n")
end

function Paquetes:llenar(col, ancho, alto)
    local function tarjeta(titulo, detalle, icono, callback)
        col[#col + 1] = P.tarjeta(ancho, P.icono(icono), titulo, detalle, nil, true, callback)
        col[#col + 1] = VerticalSpan:new{ width = P.px(8) }
        alto = alto - P.ALTO - P.px(8)
    end
    tarjeta("Buscar", "Por nombre o descripción", 0xF002, function() self:buscar() end)
    tarjeta("Actualizaciones", "Actualizar la lista o todos los paquetes", 0xF021, function() self:actualizar() end)
    tarjeta("Estado", self:detalle(), 0xF05A, function() self:verEstado() end)
    if self.buscando then
        tarjeta("Ver instalados", "Paquetes elegidos en esta tablet", 0xF03A, function()
            self.buscando, self.pagina = false, 1
            self:armar()
        end)
    end
    local filas = self.buscando and M.resultados or self.instalados
    local rotulo = self.buscando and (#filas == 0 and "Sin resultados" or "Resultados")
        or "Instalados por el usuario"
    self:listar(col, ancho, alto, rotulo, filas, function(r)
        return P.tarjeta(ancho, nil, r.nombre, r.detalle, nil, false,
            function() self:iniciar("detalle", r.nombre) end)
    end)
end

function M.abrir()
    if M.abierta and not M.abierta.cerrada then return end
    ffi.C.paquetes_mkdir(dir, 448) -- 0700
    local info = lfs.symlinkattributes(dir)
    if not info or info.mode ~= "directory" or info.permissions ~= "rwx------"
        or info.uid ~= ffi.C.paquetes_geteuid() then
        return P.aviso("No se pudo preparar la carpeta de paquetes.")
    end
    local pantalla = Paquetes:new{ buscando = M.resultados ~= nil }
    M.abierta = pantalla
    UIManager:show(pantalla)
    if not pantalla.estado.id and #pantalla.instalados == 0 then pantalla:iniciar("instalados") end
end

return M
