-- Piezas comunes de las pantallas propias de la tablet: mismas barras, tarjetas, letra e iconos que el inicio.
local CenterContainer = require("ui/widget/container/centercontainer")
local Device = require("device")
local Font = require("ui/font")
local FrameContainer = require("ui/widget/container/framecontainer")
local Geom = require("ui/geometry")
local GestureRange = require("ui/gesturerange")
local HorizontalGroup = require("ui/widget/horizontalgroup")
local HorizontalSpan = require("ui/widget/horizontalspan")
local InputContainer = require("ui/widget/container/inputcontainer")
local LeftContainer = require("ui/widget/container/leftcontainer")
local OverlapGroup = require("ui/widget/overlapgroup")
local TopContainer = require("ui/widget/container/topcontainer")
local UIManager = require("ui/uimanager")
local VerticalGroup = require("ui/widget/verticalgroup")
local VerticalSpan = require("ui/widget/verticalspan")
local Widget = require("ui/widget/widget")
local Screen = Device.screen

local AA = require("infra/sui_aa_paint")
local Backdrop = require("infra/sui_backdrop")
local SectionLabel = require("engines/sui_section_label")
local Style = require("features/sui_style")
local UI = require("infra/sui_core")

local px = function(n) return Screen:scaleBySize(n) end
local NEGRO, GRIS = Style.COLOR.text_primary, Style.COLOR.text_dim
local CLARO = Style.COLOR.gray

local Dibujo = Widget:extend{}
function Dibujo:getSize() return Geom:new{ w = self.w, h = self.h } end
function Dibujo:paintTo(bb, x, y) self.pintar(bb, x, y, self.w, self.h) end

local function interruptor(si)
    return Dibujo:new{ w = px(38), h = px(21), pintar = function(bb, x, y, w, h)
        local b, d = px(2), h - 2 * px(4)
        AA.fillRoundedRect(bb, x, y, w, h, h / 2, NEGRO, 255)
        if not si then AA.fillRoundedRect(bb, x + b, y + b, w - 2 * b, h - 2 * b, (h - 2 * b) / 2, Style.COLOR.surface, 255) end
        AA.fillRoundedRect(bb, si and x + w - px(4) - d or x + px(4), y + px(4), d, d, d / 2,
            si and Style.COLOR.surface or NEGRO, 255)
    end }
end

local function barras(n)
    return Dibujo:new{ w = px(19), h = px(16), pintar = function(bb, x, y, _, h)
        for i = 1, 4 do
            local alto = math.floor(h * i / 4)
            AA.fillRoundedRect(bb, x + (i - 1) * px(5), y + h - alto, px(3), alto, px(1), i <= n and NEGRO or CLARO, 255)
        end
    end }
end

local function tilde()
    return Dibujo:new{ w = px(17), h = px(14), pintar = function(bb, x, y, w, h)
        local g = px(2)
        local x1, y1, x2, y2 = x, y, x + w, y + h
        AA.strokeCapsule(bb, x + g, y + h * 0.55, x + w * 0.38, y + h - g, g, NEGRO, x1, y1, x2, y2)
        AA.strokeCapsule(bb, x + w * 0.38, y + h - g, x + w - g, y + g, g, NEGRO, x1, y1, x2, y2)
    end }
end

local function texto(t, tam, negrita, color, ancho)
    return UI.makeColoredText{
        text = t, face = Font:getFace(Style.FACE_REGULAR, tam), bold = negrita, fgcolor = color or NEGRO,
        max_width = ancho, truncate_with_ellipsis = true, padding = 0,
    }
end

local Tocable = InputContainer:extend{}
function Tocable:init()
    self.dimen = Geom:new(self[1]:getSize())
    self.ges_events = { TapTocable = { GestureRange:new{ ges = "tap", range = function() return self.dimen end } } }
end
function Tocable:onTapTocable() self.accion() return true end

local ALTO, RADIO, PAD = px(50), px(12), px(14)

-- izquierda/derecha: widgets opcionales. fuerte: titulo en negrita.
local function tarjeta(ancho, izquierda, titulo, detalle, derecha, fuerte, accion)
    local sup = Backdrop.resolveDefault("card")
    local dentro = ancho - 2 * PAD
    local wi = izquierda and izquierda:getSize().w + PAD or 0
    local wd = derecha and derecha:getSize().w + PAD or 0
    local fila = HorizontalGroup:new{ align = "center" }
    if izquierda then
        fila[#fila + 1] = izquierda
        fila[#fila + 1] = HorizontalSpan:new{ width = PAD }
    end
    fila[#fila + 1] = LeftContainer:new{
        dimen = Geom:new{ w = dentro - wi - wd, h = ALTO },
        VerticalGroup:new{ align = "left",
            texto(titulo, 15, fuerte, nil, dentro - wi - wd),
            VerticalSpan:new{ width = px(2) },
            texto(detalle, 11, false, GRIS, dentro - wi - wd),
        },
    }
    if derecha then
        fila[#fila + 1] = HorizontalSpan:new{ width = PAD }
        fila[#fila + 1] = derecha
    end
    return Tocable:new{
        accion = accion,
        Backdrop.RoundedFrame:new{
            width = ancho, height = ALTO, radius = RADIO, padding_left = PAD, padding_right = PAD,
            bordersize = sup.border_sz, background = sup.color, color = Style.COLOR.text_primary,
            CenterContainer:new{ dimen = Geom:new{ w = dentro, h = ALTO - 2 * sup.border_sz }, fila },
        },
    }
end

-- Glifo de la fuente de simbolos (la misma de los botones del inicio).
local function icono(codigo, tam)
    return UI.makeColoredText{ text = require("util").unicodeCodepointToUtf8(codigo),
        face = Font:getFace(Style.FACE_ICONS, tam or 20), fgcolor = NEGRO, padding = 0 }
end

-- ------------------------------------------------------------------ pantalla base
-- Una pantalla define: title, cada (segundos entre latidos, opcional) y
--   leer()                  toma datos nuevos (se llama al abrir y en cada latido)
--   huella()                texto con todo lo que se ve; si no cambio, no se redibuja
--   llenar(col, ancho, alto) agrega tarjetas a la columna
--   al_latir()              opcional, tras leer(), en cada latido
--   al_salir()              opcional, al cerrarse
local Pantalla = InputContainer:extend{ name = "tableta_pantalla", covers_fullscreen = true, title = "", cada = 2 }
local CABEZA = px(64)

function Pantalla:init()
    self.dimen = Geom:new{ x = 0, y = 0, w = Screen:getWidth(), h = Screen:getHeight() }
    self.pagina, self.paginas, self.tic, self.rotulos = 1, 1, 0, {}
    self.key_events = { Close = { { Device.input.group.Back } } }
    self.marco = TopContainer:new{ dimen = Geom:new{ w = self.dimen.w, h = UI.getContentHeight() }, VerticalSpan:new{ width = 0 } }
    self[1] = self.marco
    self._navbar_height_reduced = true -- el alto ya descuenta las barras; sin esto SimpleUI baja el contenido dos veces
    self.paso = function() self:latir() end
    self:leer()
    self:armar()
end

function Pantalla:leer() end
function Pantalla:huella() return tostring(self.tic) end

function Pantalla:onShow()
    UIManager:setDirty(self, "ui")
    if self.cada then UIManager:scheduleIn(self.cada, self.paso) end
    return true
end

function Pantalla:latir()
    if self.cerrada then return end
    self.tic = self.tic + 1
    self:leer()
    if self.al_latir then self:al_latir() end
    self:armar()
    UIManager:scheduleIn(self.cada, self.paso)
end

function Pantalla:armar()
    if self.cerrada then return end
    local huella = self.pagina .. "\n" .. self:huella()
    if huella == self.ultima then return end
    self.ultima = huella
    local margen = UI.SIDE_PAD() + UI.PAD
    local ancho = self.dimen.w - 2 * margen
    local col = VerticalGroup:new{ align = "left", OverlapGroup:new{
        dimen = Geom:new{ w = ancho, h = CABEZA },
        Tocable:new{ accion = function() self:onClose() end,
            LeftContainer:new{ dimen = Geom:new{ w = px(56), h = CABEZA },
                UI.makeColoredText{ text = Style.icon("chevron_left"), face = Font:getFace(Style.FACE_ICONS, 20), fgcolor = NEGRO, padding = 0 } } },
        CenterContainer:new{ dimen = Geom:new{ w = ancho, h = CABEZA },
            UI.makeColoredText{ text = self.title, face = Font:getFace(Style.FACE_BOLD, 38), bold = true, fgcolor = NEGRO, padding = 0 } },
    } }
    self:llenar(col, ancho, UI.getContentHeight() - CABEZA)
    self.marco[1] = FrameContainer:new{ bordersize = 0, padding = 0, padding_left = margen, padding_right = margen, col }
    UIManager:setDirty(self, "ui")
end

-- Titulo de seccion y tarjetas de `lista` por paginas, en el alto que queda.
-- fila(elemento, ancho) devuelve la tarjeta.
function Pantalla:listar(col, ancho, alto, titulo, lista, fila)
    local caben = math.max(1, math.floor((alto - px(16) - px(44)) / (ALTO + px(8))))
    self.paginas = math.max(1, math.ceil(#lista / caben))
    self.pagina = math.min(self.pagina, self.paginas)
    col[#col + 1] = VerticalSpan:new{ width = px(16) }
    local rotulo = SectionLabel.get(self.rotulos, "lista", {
        text = titulo, page = self.pagina, npages = self.paginas,
        right_text = self.paginas > 1 and self.pagina .. "/" .. self.paginas or nil,
    }, ancho + 2 * UI.PAD, nil, function(_, d) self:pasar(d) end)
    local h = rotulo:getSize().h
    rotulo.overlap_offset = { -UI.PAD, 0 } -- el rotulo trae su propio margen lateral
    col[#col + 1] = OverlapGroup:new{ dimen = Geom:new{ w = ancho, h = h }, rotulo }
    for i = (self.pagina - 1) * caben + 1, math.min(#lista, self.pagina * caben) do
        col[#col + 1] = fila(lista[i], ancho)
        col[#col + 1] = VerticalSpan:new{ width = px(8) }
    end
end

function Pantalla:pasar(d)
    self.pagina = math.max(1, math.min(self.paginas, self.pagina + d))
    self:armar()
end

function Pantalla:onClose()
    UIManager:close(self)
    return true
end

function Pantalla:onCloseWidget()
    if self.cerrada then return end
    self.cerrada = true
    UIManager:unschedule(self.paso)
    if self.al_salir then self:al_salir() end
    pcall(SectionLabel.release, self.rotulos)
    UIManager:setDirty(nil, "ui")
end

UI.BarInjection.register{ id = "tableta_pantalla", widget_name = "tableta_pantalla", is_pageable = false }

return {
    px = px, NEGRO = NEGRO, GRIS = GRIS, CLARO = CLARO, ALTO = ALTO, RADIO = RADIO, PAD = PAD,
    Dibujo = Dibujo, Tocable = Tocable, Pantalla = Pantalla,
    texto = texto, icono = icono, tarjeta = tarjeta, interruptor = interruptor, barras = barras, tilde = tilde,
    aviso = function(t) UI.Notify.toast(t, 4) end,
}
