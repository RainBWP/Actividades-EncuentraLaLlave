/* ui.c - Interfaz pintada a mano (GDI) con el diseño RainBW de claude.md:
   4 colores, esquinas rectas, bordes gruesos, sin sombras, header invertido */
#include "app.h"

Ui ui;

#define BASE_W 900          /* tamaño lógico del área cliente (a 96 DPI) */
#define BASE_H 640
#define MARGEN_BOTON 4      /* banda alrededor del botón para el anillo de foco (2px + 2px de separación) */

static int g_fuentesEmpotradas = 0;
static WCHAR caraTitulo[LF_FACESIZE], caraNegra[LF_FACESIZE], caraSans[LF_FACESIZE], caraCond[LF_FACESIZE];
static int pesoTitulo = 1000, pesoNegra = 900;

int S(int v)
{
    float f = (float)v * ui.escala;
    return (int)(f >= 0 ? f + 0.5f : f - 0.5f);
}

static RECT R(int x, int y, int w, int h)
{
    RECT r = { S(x), S(y), S(x + w), S(y + h) };
    return r;
}

/* ================= Tema claro / oscuro ================= */

BOOL Ui_LeerTema(void)
{
    BOOL oscuro = FALSE;
#if defined(FORZAR_OSCURO)          /* solo para probar: -DFORZAR_OSCURO / -DFORZAR_CLARO */
    oscuro = TRUE;
#elif defined(FORZAR_CLARO)
    oscuro = FALSE;
#else
    DWORD v = 1, tam = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &tam) == ERROR_SUCCESS)
        oscuro = (v == 0);
#endif
    BOOL cambio = !ui.brFondo || oscuro != ui.t.oscuro;
    ui.t.oscuro = oscuro;
    ui.t.texto  = oscuro ? RB_AMARILLO : RB_NEGRO;
    ui.t.fondo  = oscuro ? RB_NEGRO : RB_AMARILLO;
    ui.t.acento = RB_BLANCO;      /* borde de botones */
    ui.t.deshab = RB_GRIS;        /* solo para deshabilitado / pendiente */
    if (cambio) {
        if (ui.brFondo) DeleteObject(ui.brFondo);
        ui.brFondo = CreateSolidBrush(ui.t.fondo);
    }
    return cambio;
}

typedef HRESULT (WINAPI *PFN_DwmAtributo)(HWND, DWORD, LPCVOID, DWORD);

/* Barra de título oscura (dwmapi se carga en tiempo de ejecución) y repintado completo */
void Ui_AplicarTema(HWND hwnd)
{
    static PFN_DwmAtributo fn = NULL;
    static BOOL buscado = FALSE;
    if (!buscado) {
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) fn = (PFN_DwmAtributo)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute");
        buscado = TRUE;
    }
    if (fn && hwnd) {
        BOOL val = ui.t.oscuro;
        if (FAILED(fn(hwnd, 20, &val, sizeof val))) fn(hwnd, 19, &val, sizeof val);
    }
    if (hwnd) RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

/* ================= Fuentes ================= */

static BOOL CALLBACK EnumFuente(HMODULE mod, LPCWSTR tipo, LPWSTR nombre, LONG_PTR param)
{
    (void)param;
    HRSRC res = FindResourceW(mod, nombre, tipo);
    if (!res) return TRUE;
    HGLOBAL hg = LoadResource(mod, res);
    DWORD tam = SizeofResource(mod, res);
    void *datos = hg ? LockResource(hg) : NULL;
    DWORD cuantas = 0;
    if (datos && tam && AddFontMemResourceEx(datos, tam, NULL, &cuantas) && cuantas)
        g_fuentesEmpotradas++;
    return TRUE;
}

void Ui_CargarFuentesEmpotradas(HINSTANCE hInst)
{
#ifdef FORZAR_SEGOE                  /* solo para probar el respaldo sin fuentes empotradas */
    (void)hInst;
    return;
#endif
    EnumResourceNamesW(hInst, L"FUENTE", EnumFuente, 0);
}

static HFONT Crear(const WCHAR *cara, int px, int peso)
{
    return CreateFontW(-S(px), 0, 0, 0, peso, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, cara);
}

/* ¿GDI entrega de verdad esa cara (y no una sustituta)? */
static BOOL Disponible(const WCHAR *cara, int peso)
{
    WCHAR real[LF_FACESIZE] = L"";
    HFONT f = CreateFontW(-20, 0, 0, 0, peso, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, cara);
    if (!f) return FALSE;
    HDC dc = GetDC(NULL);
    HGDIOBJ v = SelectObject(dc, f);
    GetTextFaceW(dc, LF_FACESIZE, real);
    SelectObject(dc, v);
    ReleaseDC(NULL, dc);
    DeleteObject(f);
    return Cad_IgualSinMayus(real, cara);
}

/* Sofia Sans empotradas; si no están, Segoe UI (Black para títulos si existe) */
static void ElegirCaras(void)
{
    ui.sofia = g_fuentesEmpotradas > 0 &&
               Disponible(L"Sofia Sans ExtraBlack", 1000) && Disponible(L"Sofia Sans Black", 900) &&
               Disponible(L"Sofia Sans", FW_NORMAL) && Disponible(L"Sofia Sans Condensed", FW_NORMAL);
    if (ui.sofia) {
        Cad_Copiar(caraTitulo, LF_FACESIZE, L"Sofia Sans ExtraBlack");
        Cad_Copiar(caraNegra, LF_FACESIZE, L"Sofia Sans Black");
        Cad_Copiar(caraSans, LF_FACESIZE, L"Sofia Sans");
        Cad_Copiar(caraCond, LF_FACESIZE, L"Sofia Sans Condensed");
        pesoTitulo = 1000;
        pesoNegra = 900;
    } else {
        BOOL black = Disponible(L"Segoe UI Black", FW_BLACK);
        Cad_Copiar(caraTitulo, LF_FACESIZE, black ? L"Segoe UI Black" : L"Segoe UI");
        Cad_Copiar(caraNegra, LF_FACESIZE, black ? L"Segoe UI Black" : L"Segoe UI");
        Cad_Copiar(caraSans, LF_FACESIZE, L"Segoe UI");
        Cad_Copiar(caraCond, LF_FACESIZE, L"Segoe UI");
        pesoTitulo = black ? FW_BLACK : FW_BOLD;
        pesoNegra = black ? FW_BLACK : FW_BOLD;
    }
}

static void BorrarFuentes(void)
{
    HFONT *f[] = { &ui.fTitulo, &ui.fKicker, &ui.fSubHeader, &ui.fH1, &ui.fH2, &ui.fH3, &ui.fPista, &ui.fPistaB,
                   &ui.fPistaChica, &ui.fPistaChicaB, &ui.fTexto, &ui.fTextoB, &ui.fChico, &ui.fChicoB, &ui.fBoton,
                   &ui.fEdit, &ui.fCodigo, &ui.fNota, &ui.fNotaHeader, &ui.fDlg, &ui.fDlgB };
    for (size_t i = 0; i < sizeof f / sizeof f[0]; i++)
        if (*f[i]) { DeleteObject(*f[i]); *f[i] = NULL; }
}

static void CrearFuentes(void)
{
    static BOOL elegidas = FALSE;
    if (!elegidas) { ElegirCaras(); elegidas = TRUE; }
    BorrarFuentes();
    ui.fTitulo      = Crear(caraTitulo, 58, pesoTitulo);   /* título del header, MAYÚSCULAS */
    ui.fKicker      = Crear(caraSans, 20, FW_NORMAL);
    ui.fSubHeader   = Crear(caraCond, 21, FW_NORMAL);
    ui.fH1          = Crear(caraNegra, 34, pesoNegra);
    ui.fH2          = Crear(caraNegra, 26, pesoNegra);
    ui.fH3          = Crear(caraNegra, 21, pesoNegra);
    ui.fPista       = Crear(caraCond, 28, FW_NORMAL);
    ui.fPistaB      = Crear(caraCond, 28, FW_BOLD);
    ui.fPistaChica  = Crear(caraCond, 22, FW_NORMAL);
    ui.fPistaChicaB = Crear(caraCond, 22, FW_BOLD);
    ui.fTexto       = Crear(caraCond, 20, FW_NORMAL);
    ui.fTextoB      = Crear(caraCond, 20, FW_BOLD);
    ui.fChico       = Crear(caraCond, 17, FW_NORMAL);
    ui.fChicoB      = Crear(caraCond, 17, FW_BOLD);
    ui.fBoton       = Crear(caraCond, 21, FW_BOLD);
    ui.fEdit        = Crear(caraCond, 26, FW_NORMAL);
    ui.fCodigo      = Crear(caraTitulo, 54, pesoTitulo);
    ui.fNota        = Crear(caraTitulo, 132, pesoTitulo);
    ui.fNotaHeader  = Crear(caraTitulo, 62, pesoTitulo);
    ui.fDlg         = Crear(caraCond, 17, FW_NORMAL);
    ui.fDlgB        = Crear(caraNegra, 17, pesoNegra);
}

/* ================= DPI y tamaño de ventana ================= */

typedef UINT (WINAPI *PFN_DpiVentana)(HWND);
typedef BOOL (WINAPI *PFN_AjustarDpi)(LPRECT, DWORD, BOOL, DWORD, UINT);

static UINT DpiDe(HWND hwnd)
{
#ifdef FORZAR_DPI                    /* solo para probar el diseño a otra escala: -DFORZAR_DPI=144 */
    (void)hwnd;
    return FORZAR_DPI;
#endif
    static PFN_DpiVentana fn = NULL;
    static BOOL buscado = FALSE;
    if (!buscado) {
        fn = (PFN_DpiVentana)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
        buscado = TRUE;
    }
    if (fn && hwnd) return fn(hwnd);
    HDC dc = GetDC(NULL);
    UINT d = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    return d ? d : 96;
}

static void AjustarRect(RECT *r, UINT dpi)
{
    static PFN_AjustarDpi fn = NULL;
    static BOOL buscado = FALSE;
    if (!buscado) {
        fn = (PFN_AjustarDpi)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi");
        buscado = TRUE;
    }
    if (fn) fn(r, ESTILO_VENTANA, FALSE, 0, dpi);
    else AdjustWindowRectEx(r, ESTILO_VENTANA, FALSE, 0);
}

/* Calcula escala (DPI, y que quepa en la pantalla), recrea fuentes y coloca la ventana */
void Ui_AjustarDpi(HWND hwnd, UINT dpi, const RECT *sugerido)
{
    if (!dpi) dpi = DpiDe(hwnd);
    ui.dpi = dpi;
    HMONITOR mon = sugerido ? MonitorFromRect(sugerido, MONITOR_DEFAULTTONEAREST)
                            : MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);
    RECT area = mi.rcWork;

    float esc = (float)dpi / 96.0f;
    RECT rc = { 0, 0, (LONG)(BASE_W * esc + 0.5f), (LONG)(BASE_H * esc + 0.5f) };
    AjustarRect(&rc, dpi);
    int extraW = (rc.right - rc.left) - (int)(BASE_W * esc + 0.5f);
    int extraH = (rc.bottom - rc.top) - (int)(BASE_H * esc + 0.5f);
    int libreW = (area.right - area.left) - extraW;
    int libreH = (area.bottom - area.top) - extraH;
    if (BASE_W * esc > libreW || BASE_H * esc > libreH) {     /* pantalla chica: reduce */
        float fw = (float)libreW / (BASE_W * esc), fh = (float)libreH / (BASE_H * esc);
        esc *= (fw < fh ? fw : fh);
    }
    ui.escala = esc;
    ui.ancho = (int)(BASE_W * esc + 0.5f);
    ui.alto  = (int)(BASE_H * esc + 0.5f);
    CrearFuentes();
    if (ui.hEditNombre) SendMessageW(ui.hEditNombre, WM_SETFONT, (WPARAM)ui.fEdit, TRUE);
    if (ui.hEditLlave)  SendMessageW(ui.hEditLlave,  WM_SETFONT, (WPARAM)ui.fEdit, TRUE);

    RECT v = { 0, 0, ui.ancho, ui.alto };
    AjustarRect(&v, dpi);
    int w = v.right - v.left, h = v.bottom - v.top;
    int cx, cy;
    if (sugerido) { cx = (sugerido->left + sugerido->right) / 2; cy = (sugerido->top + sugerido->bottom) / 2; }
    else          { cx = (area.left + area.right) / 2;          cy = (area.top + area.bottom) / 2; }
    int x = cx - w / 2, y = cy - h / 2;
    if (x + w > area.right) x = area.right - w;
    if (y + h > area.bottom) y = area.bottom - h;
    if (x < area.left) x = area.left;
    if (y < area.top) y = area.top;
    SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    Ui_Distribuir();
    InvalidateRect(hwnd, NULL, TRUE);
}

/* ================= Controles ================= */

static LRESULT CALLBACK BotonProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    (void)ref;
    switch (m) {
    case WM_MOUSEMOVE:
        if (ui.hover != h) {
            HWND antes = ui.hover;
            ui.hover = h;
            if (antes) InvalidateRect(antes, NULL, FALSE);
            InvalidateRect(h, NULL, FALSE);
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
        }
        break;
    case WM_MOUSELEAVE:
        if (ui.hover == h) { ui.hover = NULL; InvalidateRect(h, NULL, FALSE); }
        break;
    case WM_SETCURSOR:
        if (IsWindowEnabled(h)) { SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND)); return TRUE; }
        SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_NO));       /* cursor: not-allowed */
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, BotonProc, id);
        break;
    }
    return DefSubclassProc(h, m, w, l);
}

/* invertido = el botón está sobre un bloque invertido (para pintar bien la banda del foco) */
void Ui_PrepararBoton(HWND boton, BOOL invertido)
{
    SetWindowLongPtrW(boton, GWLP_USERDATA, (LONG_PTR)invertido);
    SetWindowSubclass(boton, BotonProc, 1, 0);
}

static HWND CrearBoton(HWND padre, int id, const WCHAR *texto, BOOL invertido)
{
    HWND b = CreateWindowExW(0, L"BUTTON", texto, WS_CHILD | WS_TABSTOP | BS_OWNERDRAW,
                             0, 0, 10, 10, padre, (HMENU)(INT_PTR)id, g.hInst, NULL);
    Ui_PrepararBoton(b, invertido);
    return b;
}

static HWND CrearEdit(HWND padre, int id, DWORD estilo, int limite, const WCHAR *ayuda)
{
    HWND e = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | estilo,
                             0, 0, 10, 10, padre, (HMENU)(INT_PTR)id, g.hInst, NULL);
    SendMessageW(e, EM_SETLIMITTEXT, (WPARAM)limite, 0);
    SendMessageW(e, EM_SETCUEBANNER, TRUE, (LPARAM)ayuda);   /* visible aunque tenga el foco */
    return e;
}

void Ui_CrearControles(HWND hwnd)
{
    Ui_LeerTema();
    ui.hEditNombre   = CrearEdit(hwnd, IDC_NOMBRE, 0, 40, L"tu nombre y apellido");
    ui.hBtnEmpezar   = CrearBoton(hwnd, IDC_EMPEZAR, L"empezar", FALSE);
    ui.hEditLlave    = CrearEdit(hwnd, IDC_LLAVE, ES_CENTER, 60, L"ej. 3FA9C21B");
    ui.hBtnComprobar = CrearBoton(hwnd, IDC_COMPROBAR, L"comprobar", FALSE);
    ui.hBtnPista     = CrearBoton(hwnd, IDC_PISTA, L"pista", FALSE);
    ui.hBtnRendirse  = CrearBoton(hwnd, IDC_RENDIRSE, L"rendirse", FALSE);
    ui.hBtnSiguiente = CrearBoton(hwnd, IDC_SIGUIENTE, L"siguiente nivel", TRUE);
    ui.hBtnCopiar    = CrearBoton(hwnd, IDC_COPIAR, L"copiar ruta", FALSE);
    ui.hBtnSalir     = CrearBoton(hwnd, IDC_SALIR, L"salir", FALSE);
}

/* ================= Distribución ================= */

/* Marcos de los campos de texto (los pinta la ventana principal) */
static RECT rcMarcoNombre, rcMarcoLlave;

static void Colocar(HWND h, BOOL visible, RECT r)
{
    if (visible) {
        SetWindowPos(h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else if (IsWindowVisible(h)) {
        if (GetFocus() == h) SetFocus(g.hwnd);
        ShowWindow(h, SW_HIDE);
    }
}

/* El botón ocupa r; su ventana es un poco más grande para que quepa el anillo de foco */
static void ColocarBoton(HWND h, BOOL visible, RECT r)
{
    InflateRect(&r, S(MARGEN_BOTON), S(MARGEN_BOTON));
    Colocar(h, visible, r);
}

/* Coloca un EDIT centrado verticalmente dentro de su marco */
static void ColocarEdit(HWND e, BOOL visible, RECT marco)
{
    if (!visible) { Colocar(e, FALSE, marco); return; }
    HDC dc = GetDC(e);
    HGDIOBJ v = SelectObject(dc, ui.fEdit);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, v);
    ReleaseDC(e, dc);
    int alto = tm.tmHeight + S(2);
    int pad = S(16);
    RECT r = { marco.left + pad, marco.top + (marco.bottom - marco.top - alto) / 2, marco.right - pad, 0 };
    r.bottom = r.top + alto;
    Colocar(e, TRUE, r);
}

void Ui_Distribuir(void)
{
    if (!ui.hBtnEmpezar) return;
    int n = g.nivel - 1;
    BOOL inicio = g.pantalla == PANT_INICIO;
    BOOL juego  = g.pantalla == PANT_JUEGO;
    BOOL fin    = g.pantalla == PANT_FINAL;
    BOOL activo = juego && !g.nivelSuperado && !g.nivelFallido;
    BOOL desbloq = juego && n >= 0 && g.errores[n] >= 3;

    rcMarcoNombre = R(36, 192, 520, 60);
    rcMarcoLlave  = R(214, 546, 206, 52);

    ColocarEdit(ui.hEditNombre, inicio, rcMarcoNombre);
    ColocarBoton(ui.hBtnEmpezar, inicio, R(580, 192, 220, 60));

    ColocarEdit(ui.hEditLlave, activo, rcMarcoLlave);
    ColocarBoton(ui.hBtnComprobar, activo, R(436, 546, 150, 52));
    ColocarBoton(ui.hBtnPista,     activo, R(602, 546, 116, 52));
    ColocarBoton(ui.hBtnRendirse,  activo, R(734, 546, 130, 52));
    ColocarBoton(ui.hBtnCopiar,    activo && g.reto.rutaCopiable[0], R(704, 260, 160, 52));
    EnableWindow(ui.hBtnPista, activo && desbloq && !g.pistaUsada);
    EnableWindow(ui.hBtnRendirse, activo && desbloq);

    BOOL siguiente = juego && (g.nivelSuperado || g.nivelFallido);
    SetWindowTextW(ui.hBtnSiguiente, g.nivelFallido ? L"reintentar"
                                   : (g.nivel >= NUM_NIVELES ? L"ver mis resultados" : L"siguiente nivel"));
    ColocarBoton(ui.hBtnSiguiente, siguiente, R(584, 522, 252, 56));

    ColocarBoton(ui.hBtnSalir, fin, R(36, 578, 200, 50));

    InvalidateRect(ui.hBtnSiguiente, NULL, FALSE);
    InvalidateRect(ui.hBtnPista, NULL, FALSE);
    InvalidateRect(ui.hBtnRendirse, NULL, FALSE);
}

/* ================= Primitivas de dibujo (todo recto) ================= */

static void Rect(HDC dc, RECT r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

/* Rectángulo con borde interior de 'grosor' (0 = sin borde) */
static void Caja(HDC dc, RECT r, COLORREF relleno, COLORREF borde, int grosor)
{
    if (grosor > 0) {
        Rect(dc, r, borde);
        InflateRect(&r, -grosor, -grosor);
    }
    Rect(dc, r, relleno);
}

/* Solo el borde (sin relleno) */
static void Marco(HDC dc, RECT r, COLORREF c, int g_)
{
    RECT a = { r.left, r.top, r.right, r.top + g_ }, b = { r.left, r.bottom - g_, r.right, r.bottom };
    RECT i = { r.left, r.top, r.left + g_, r.bottom }, d = { r.right - g_, r.top, r.right, r.bottom };
    Rect(dc, a, c); Rect(dc, b, c); Rect(dc, i, c); Rect(dc, d, c);
}

/* Borde punteado de rayas rectas */
static void MarcoPunteado(HDC dc, RECT r, COLORREF c, int g_, int raya, int hueco)
{
    for (int x = r.left; x < r.right; x += raya + hueco) {
        int x2 = x + raya < r.right ? x + raya : r.right;
        RECT a = { x, r.top, x2, r.top + g_ }, b = { x, r.bottom - g_, x2, r.bottom };
        Rect(dc, a, c); Rect(dc, b, c);
    }
    for (int y = r.top; y < r.bottom; y += raya + hueco) {
        int y2 = y + raya < r.bottom ? y + raya : r.bottom;
        RECT a = { r.left, y, r.left + g_, y2 }, b = { r.right - g_, y, r.right, y2 };
        Rect(dc, a, c); Rect(dc, b, c);
    }
}

static void Texto(HDC dc, const WCHAR *t, RECT r, HFONT f, COLORREF c, UINT formato)
{
    HGDIOBJ v = SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, t, -1, &r, formato | DT_NOPREFIX);
    SelectObject(dc, v);
}

static int AnchoTexto(HDC dc, const WCHAR *t, HFONT f)
{
    SIZE sz;
    HGDIOBJ v = SelectObject(dc, f);
    GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz);
    SelectObject(dc, v);
    return sz.cx;
}

static int AltoTexto(HDC dc, const WCHAR *t, int ancho, HFONT f)
{
    RECT r = { 0, 0, ancho, 0 };
    HGDIOBJ v = SelectObject(dc, f);
    DrawTextW(dc, t, -1, &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX | DT_EDITCONTROL);
    SelectObject(dc, v);
    return r.bottom;
}

/* Pluma de trazo con remates y uniones redondeados (estilo coolicons) */
static HPEN Pluma(int grosor, COLORREF c)
{
    LOGBRUSH lb = { BS_SOLID, c, 0 };
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, (DWORD)(grosor > 1 ? grosor : 1),
                        &lb, 0, NULL);
}

/* Icono de llave de trazo: anillo, vástago y dos dientes */
static void IconoLlave(HDC dc, int x, int cy, int alto, int grosor, COLORREF c)
{
    HPEN p = Pluma(grosor, c);
    HGDIOBJ vp = SelectObject(dc, p), vb = SelectObject(dc, GetStockObject(NULL_BRUSH));
    int r = alto / 2;
    Ellipse(dc, x, cy - r, x + 2 * r, cy + r);
    int ini = x + 2 * r, fin = x + alto * 2 + r;
    MoveToEx(dc, ini, cy, NULL);
    LineTo(dc, fin, cy);
    MoveToEx(dc, fin, cy, NULL);
    LineTo(dc, fin, cy + alto * 2 / 5);
    MoveToEx(dc, fin - alto / 2, cy, NULL);
    LineTo(dc, fin - alto / 2, cy + alto * 3 / 10);
    SelectObject(dc, vp);
    SelectObject(dc, vb);
    DeleteObject(p);
}

/* Icono de archivo con flecha hacia abajo (zona para soltar) */
static void IconoArchivo(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    int d = w / 3, g_ = S(3);
    HPEN p = Pluma(g_, c);
    HGDIOBJ vp = SelectObject(dc, p), vb = SelectObject(dc, GetStockObject(NULL_BRUSH));
    POINT pt[6] = { { x, y }, { x + w - d, y }, { x + w, y + d }, { x + w, y + h }, { x, y + h }, { x, y } };
    Polyline(dc, pt, 6);
    MoveToEx(dc, x + w - d, y, NULL);
    LineTo(dc, x + w - d, y + d);
    LineTo(dc, x + w, y + d);
    int cx = x + w / 2, a = y + d + S(2), b = y + h - S(8);
    MoveToEx(dc, cx, a, NULL);
    LineTo(dc, cx, b);
    MoveToEx(dc, cx - S(7), b - S(7), NULL);
    LineTo(dc, cx, b);
    LineTo(dc, cx + S(7), b - S(7));
    SelectObject(dc, vp);
    SelectObject(dc, vb);
    DeleteObject(p);
}

static void IconoPalomita(HDC dc, int cx, int cy, int tam, COLORREF c)
{
    HPEN p = Pluma(S(8), c);
    HGDIOBJ vp = SelectObject(dc, p);
    POINT pt[3] = { { cx - tam / 2, cy }, { cx - tam / 7, cy + tam * 3 / 8 }, { cx + tam / 2, cy - tam * 3 / 8 } };
    Polyline(dc, pt, 3);
    SelectObject(dc, vp);
    DeleteObject(p);
}

/* ---------- Texto con chips ----------
   Lo que va entre *asteriscos* se dibuja como "chip" invertido (fondo color de texto).
   Respeta \n, parte por palabras y corta palabras muy largas (rutas). Devuelve el alto usado. */
typedef struct { const WCHAR *s; int n; BOOL neg, esp, ini, fin; int saltos; } Pieza;
#define MAX_PIEZAS 512

static int TextoRico(HDC dc, const WCHAR *texto, RECT rc, HFONT fN, HFONT fB,
                     COLORREF col, COLORREF chip, COLORREF colChip, BOOL dibujar)
{
    static Pieza pz[MAX_PIEZAS];
    int np = 0, saltos = 0;
    BOOL neg = FALSE, esp = FALSE;
    for (const WCHAR *p = texto; *p && np < MAX_PIEZAS;) {
        if (*p == L'*') { neg = !neg; p++; continue; }
        if (*p == L' ') { esp = TRUE; p++; continue; }
        if (*p == L'\n') { saltos++; esp = FALSE; p++; continue; }
        const WCHAR *ini = p;
        while (*p && *p != L'*' && *p != L' ' && *p != L'\n') p++;
        pz[np].s = ini; pz[np].n = (int)(p - ini); pz[np].neg = neg; pz[np].esp = esp; pz[np].saltos = saltos;
        np++;
        esp = FALSE;
        saltos = 0;
    }
    for (int k = 0; k < np; k++) {
        pz[k].ini = pz[k].neg && (k == 0 || !pz[k - 1].neg || pz[k].saltos);
        pz[k].fin = pz[k].neg && (k == np - 1 || !pz[k + 1].neg || pz[k + 1].saltos);
    }
    HGDIOBJ viejo = SelectObject(dc, fN);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    SIZE sz;
    GetTextExtentPoint32W(dc, L" ", 1, &sz);
    int wEsp = sz.cx, alto = tm.tmHeight, lh = tm.tmHeight + S(7), pad = S(5);
    int x = rc.left, y = rc.top;
    BOOL prevNeg = FALSE;
    int finChipX = -1;            /* dónde terminó el último chip de la línea (para cerrarlo al saltar) */
    SetBkMode(dc, TRANSPARENT);

#define NUEVA_LINEA() do { \
        if (dibujar && finChipX >= 0) { RECT cierre = { finChipX, y, finChipX + pad, y + alto }; Rect(dc, cierre, chip); } \
        finChipX = -1; x = rc.left; y += lh; prevNeg = FALSE; } while (0)

    for (int i = 0; i < np;) {
        if (pz[i].saltos && i > 0) { NUEVA_LINEA(); y += lh * (pz[i].saltos - 1) + S(4); }
        int j = i + 1;
        while (j < np && !pz[j].esp && !pz[j].saltos) j++;
        int wPal = 0;
        for (int k = i; k < j; k++) {
            SelectObject(dc, pz[k].neg ? fB : fN);
            GetTextExtentPoint32W(dc, pz[k].s, pz[k].n, &sz);
            wPal += sz.cx + (pz[k].neg && (pz[k].ini || x == rc.left) ? pad : 0) + (pz[k].fin ? pad : 0);
        }
        int wE = (x > rc.left && pz[i].esp) ? wEsp : 0;
        if (x > rc.left && x + wE + wPal > rc.right) { NUEVA_LINEA(); wE = 0; }
        if (dibujar && wE && prevNeg && pz[i].neg) {          /* el chip sigue sobre el espacio */
            RECT m = { x, y, x + wE, y + alto };
            Rect(dc, m, chip);
        }
        x += wE;
        for (int k = i; k < j; k++) {
            const WCHAR *s = pz[k].s;
            int n = pz[k].n;
            SelectObject(dc, pz[k].neg ? fB : fN);
            while (n > 0) {
                int padL = pz[k].neg && (pz[k].ini || x == rc.left || s != pz[k].s) ? pad : 0;
                int padR = pz[k].fin ? pad : 0;
                int cabe = 0;
                GetTextExtentExPointW(dc, s, n, rc.right - x - padL - padR, &cabe, NULL, &sz);
                BOOL todo = cabe >= n;
                if (!todo) {
                    padR = 0;
                    GetTextExtentExPointW(dc, s, n, rc.right - x - padL, &cabe, NULL, &sz);
                    if (cabe == 0 && x > rc.left) { NUEVA_LINEA(); continue; }
                    if (cabe == 0) cabe = 1;
                    if (cabe >= n) { cabe = n; todo = TRUE; }
                }
                GetTextExtentPoint32W(dc, s, cabe, &sz);
                int w = padL + sz.cx + (todo ? padR : 0);
                if (dibujar) {
                    if (pz[k].neg) {
                        RECT m = { x, y, x + w, y + alto };
                        Rect(dc, m, chip);
                        SetTextColor(dc, colChip);
                    } else {
                        SetTextColor(dc, col);
                    }
                    TextOutW(dc, x + padL, y, s, cabe);
                }
                x += w;
                finChipX = (pz[k].neg && !(todo && padR)) ? x : -1;
                s += cabe;
                n -= cabe;
                if (n > 0) NUEVA_LINEA();
            }
            prevNeg = pz[k].neg;
        }
        i = j;
    }
    if (dibujar && finChipX >= 0) { RECT cierre = { finChipX, y, finChipX + pad, y + alto }; Rect(dc, cierre, chip); }
#undef NUEVA_LINEA
    SelectObject(dc, viejo);
    return (y + alto) - rc.top;
}

/* Prueba la fuente grande y, si no cabe, las siguientes; dibuja centrado vertical (o arriba) */
static void TextoRicoAjustado(HDC dc, const WCHAR *t, RECT rc, HFONT fN, HFONT fB, HFONT fN2, HFONT fB2,
                              HFONT fN3, HFONT fB3, BOOL centrar)
{
    int alto = rc.bottom - rc.top;
    int h = TextoRico(dc, t, rc, fN, fB, 0, 0, 0, FALSE);
    if (h > alto && fN2) { fN = fN2; fB = fB2; h = TextoRico(dc, t, rc, fN, fB, 0, 0, 0, FALSE); }
    if (h > alto && fN3) { fN = fN3; fB = fB3; h = TextoRico(dc, t, rc, fN, fB, 0, 0, 0, FALSE); }
    RECT r = rc;
    if (centrar && h < alto) r.top += (alto - h) / 2;
    TextoRico(dc, t, r, fN, fB, ui.t.texto, ui.t.texto, ui.t.fondo, TRUE);
}

/* ================= Pantallas ================= */

#define HEADER_H 124

/* Header invertido: kicker + TÍTULO + subtítulo (solo el header los lleva) */
static void PintarHeader(HDC dc, const WCHAR *kicker, const WCHAR *subtitulo)
{
    COLORREF fondo = ui.t.texto, tinta = ui.t.fondo;
    RECT h = { 0, 0, ui.ancho, S(HEADER_H) };
    Rect(dc, h, fondo);
    Texto(dc, kicker, R(36, 12, 600, 28), ui.fKicker, tinta, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    Texto(dc, L"BUSCA LA LLAVE", R(34, 36, 640, 56), ui.fTitulo, tinta, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    Texto(dc, subtitulo, R(36, 90, 600, 28), ui.fSubHeader, tinta,
          DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

    if (g.pantalla == PANT_INICIO) {
        IconoLlave(dc, S(700), S(62), S(56), S(8), tinta);
        return;
    }
    WCHAR num[8];
    StringCchPrintfW(num, 8, L"%d", g.calificacion);
    Texto(dc, L"calificación", R(664, 12, 200, 28), ui.fKicker, tinta, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    Texto(dc, num, R(664, 36, 200, 76), ui.fNotaHeader, tinta, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
}

static void PintarProgreso(HDC dc)
{
    int x0 = S(36), x1 = S(864), y0 = S(140), y1 = S(172), gap = S(8);
    int ancho = (x1 - x0 - gap * (NUM_NIVELES - 1)) / NUM_NIVELES;
    for (int i = 0; i < NUM_NIVELES; i++) {
        int nivel = i + 1;
        RECT r = { x0 + i * (ancho + gap), y0, x0 + i * (ancho + gap) + ancho, y1 };
        if (i == NUM_NIVELES - 1) r.right = x1;
        BOOL hecho = nivel < g.nivel || (nivel == g.nivel && g.nivelSuperado);
        BOOL actual = nivel == g.nivel && !hecho;
        WCHAR t[4];
        StringCchPrintfW(t, 4, L"%d", nivel);
        if (hecho) {
            Caja(dc, r, ui.t.texto, ui.t.texto, 0);
            Texto(dc, t, r, ui.fChicoB, ui.t.fondo, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        } else if (actual) {
            Caja(dc, r, ui.t.fondo, ui.t.texto, S(5));
            Texto(dc, t, r, ui.fChicoB, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        } else {            /* pendiente = todavía no disponible */
            Caja(dc, r, ui.t.fondo, ui.t.deshab, S(3));
            Texto(dc, t, r, ui.fChico, ui.t.deshab, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        }
    }
}

/* Marco de campo de texto: borde blanco de 5px; con foco, contorno de 2px separado 2px */
static void PintarMarcoEdit(HDC dc, HWND e, RECT marco)
{
    if (!IsWindowVisible(e)) return;
    Caja(dc, marco, ui.t.fondo, ui.t.acento, S(5));
    if (GetFocus() == e) {
        RECT f = marco;
        InflateRect(&f, S(4), S(4));
        Marco(dc, f, ui.t.texto, S(2));
    }
}

static void PintarInicio(HDC dc)
{
    PintarHeader(dc, L"clase de computación", L"encuentra las 10 llaves escondidas en tu computadora");
    Texto(dc, L"escribe tu nombre", R(36, 148, 600, 36), ui.fH2, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    PintarMarcoEdit(dc, ui.hEditNombre, rcMarcoNombre);

    Texto(dc, L"cómo se juega", R(36, 292, 600, 36), ui.fH2, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    static const WCHAR *titulos[3] = { L"1. busca", L"2. entrega", L"3. gana" };
    static const WCHAR *textos[3] = {
        L"lee la pista y busca el archivo con el explorador de archivos.",
        L"arrastra el archivo a esta ventana, o cópialo y pega con ctrl+v.",
        L"empiezas con 10. cada intento incorrecto resta 1 punto."
    };
    for (int i = 0; i < 3; i++) {
        RECT col = R(36 + i * 282, 338, 264, 140);
        RECT barra = { col.left, col.top, col.right, col.top + S(5) };
        Rect(dc, barra, ui.t.texto);
        RECT rt = { col.left, col.top + S(16), col.right, col.top + S(48) };
        Texto(dc, titulos[i], rt, ui.fH3, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        RECT rd = { col.left, col.top + S(54), col.right - S(8), col.bottom };
        Texto(dc, textos[i], rd, ui.fTexto, ui.t.texto, DT_WORDBREAK | DT_LEFT);
    }
    Texto(dc, L"en cada nivel escondemos un archivo de texto con una llave en tu computadora.",
          R(36, 506, 828, 30), ui.fTexto, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    Texto(dc, L"después de 3 intentos en un nivel puedes pedir una pista o una llave nueva.",
          R(36, 538, 828, 30), ui.fTextoB, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
}

static void PintarJuego(HDC dc)
{
    int n = g.nivel - 1;
    WCHAR kicker[64];
    StringCchPrintfW(kicker, 64, L"nivel %d de %d", g.nivel, NUM_NIVELES);
    PintarHeader(dc, kicker, g.nombre);
    PintarProgreso(dc);
    Texto(dc, Nivel_Titulo(g.nivel), R(36, 182, 828, 34), ui.fH2, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);

    /* Pista principal */
    RECT texto = R(36, 222, 828, 96);
    if (IsWindowVisible(ui.hBtnCopiar)) texto.right = S(684);
    if (g.nivelFallido)
        TextoRicoAjustado(dc, L"no pude esconder la llave de este nivel. presiona *reintentar* o pide ayuda "
                              L"a tu maestra o maestro.", texto, ui.fPista, ui.fPistaB, ui.fPistaChica,
                          ui.fPistaChicaB, NULL, NULL, TRUE);
    else
        TextoRicoAjustado(dc, g.reto.pista, texto, ui.fPista, ui.fPistaB, ui.fPistaChica, ui.fPistaChicaB,
                          ui.fTexto, ui.fTextoB, TRUE);

    /* Pista extra (o aviso de cuándo se activa) */
    RECT extra = R(36, 326, 828, 80);
    if (g.pistaVisible) {
        Caja(dc, extra, ui.t.fondo, ui.t.acento, S(5));
        WCHAR pe[TEXTO_PISTA + 16];
        StringCchPrintfW(pe, TEXTO_PISTA + 16, L"*pista* %ls", g.reto.pistaExtra);
        RECT r = { extra.left + S(17), extra.top + S(9), extra.right - S(17), extra.bottom - S(9) };
        TextoRicoAjustado(dc, pe, r, ui.fTexto, ui.fTextoB, ui.fChico, ui.fChicoB, NULL, NULL, TRUE);
    } else if (!g.nivelSuperado && !g.nivelFallido) {
        const WCHAR *aviso = g.pistaUsada ? L"ya usaste la pista de este nivel. ¡tú puedes!"
                           : (g.errores[n] >= 3 ? L"¿te atoraste? ya puedes usar el botón *pista*."
                                                : L"la pista se activa después de 3 intentos en este nivel.");
        TextoRicoAjustado(dc, aviso, extra, ui.fTexto, ui.fTextoB, NULL, NULL, NULL, NULL, TRUE);
    }

    if (g.nivelSuperado || g.nivelFallido) {
        /* Bloque invertido de nivel superado */
        RECT panel = R(36, 414, 828, 184);
        Rect(dc, panel, ui.t.texto);
        if (g.nivelSuperado) {
            IconoPalomita(dc, panel.left + S(64), panel.top + S(62), S(56), ui.t.fondo);
            RECT rt = { panel.left + S(124), panel.top + S(20), panel.right - S(24), panel.top + S(68) };
            Texto(dc, g.mensaje, rt, ui.fH1, ui.t.fondo, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            WCHAR sub[160];
            StringCchPrintfW(sub, 160, L"llave: %ls  \x00B7  nivel %d de %d completado", g.reto.llave, g.nivel,
                             NUM_NIVELES);
            RECT rs = { panel.left + S(124), panel.top + S(68), panel.right - S(24), panel.top + S(100) };
            Texto(dc, sub, rs, ui.fTexto, ui.t.fondo, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        } else {
            RECT rt = { panel.left + S(28), panel.top + S(24), panel.right - S(28), panel.top + S(100) };
            Texto(dc, L"algo no salió bien al esconder la llave. intentemos otra vez.", rt, ui.fH3,
                  ui.t.fondo, DT_WORDBREAK | DT_LEFT);
        }
    } else {
        /* Zona punteada para soltar */
        RECT zona = R(36, 414, 828, 74);
        MarcoPunteado(dc, zona, ui.t.texto, S(5), S(16), S(10));
        const WCHAR *l1 = L"suelta aquí el archivo o pega con ctrl+v";
        const WCHAR *l2 = L"arrástralo desde el explorador, o cópialo (ctrl+c) y pega aquí (ctrl+v)";
        int a1 = AnchoTexto(dc, l1, ui.fPistaChicaB), a2 = AnchoTexto(dc, l2, ui.fTexto);
        int icoW = S(30), icoH = S(40), sep = S(24);
        int bloque = icoW + sep + (a1 > a2 ? a1 : a2);
        int x = (zona.left + zona.right - bloque) / 2;
        if (x < zona.left + S(24)) x = zona.left + S(24);
        IconoArchivo(dc, x, (zona.top + zona.bottom - icoH) / 2, icoW, icoH, ui.t.texto);
        RECT r1 = { x + icoW + sep, zona.top + S(8), zona.right - S(16), zona.top + S(40) };
        Texto(dc, l1, r1, ui.fPistaChicaB, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        RECT r2 = { x + icoW + sep, zona.top + S(38), zona.right - S(16), zona.bottom - S(7) };
        Texto(dc, l2, r2, ui.fTexto, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

        /* Mensaje: "casi" va en caja con borde blanco; información va como texto */
        if (g.tipoMsg != MSG_NINGUNO && g.mensaje[0]) {
            RECT msg = R(36, 494, 828, 44);
            RECT rm = msg;
            if (g.tipoMsg == MSG_CASI) {
                Caja(dc, msg, ui.t.fondo, ui.t.acento, S(5));
                InflateRect(&rm, -S(18), -S(6));
            } else {
                rm.top += S(4);
                rm.bottom -= S(4);
            }
            HFONT f = ui.fTextoB;
            int h = AltoTexto(dc, g.mensaje, rm.right - rm.left, f);
            if (h > rm.bottom - rm.top) { f = ui.fChicoB; h = AltoTexto(dc, g.mensaje, rm.right - rm.left, f); }
            if (h < rm.bottom - rm.top) rm.top += (rm.bottom - rm.top - h) / 2;
            Texto(dc, g.mensaje, rm, f, ui.t.texto, DT_WORDBREAK | DT_LEFT | DT_EDITCONTROL);
        }

        /* Fila inferior: escribir la llave a mano */
        const WCHAR *et = L"¿ya tienes la llave?";
        RECT re = R(36, 546, 170, 52);
        HFONT fe = AnchoTexto(dc, et, ui.fTextoB) <= re.right - re.left ? ui.fTextoB : ui.fChicoB;
        if (AnchoTexto(dc, et, fe) <= re.right - re.left) {
            Texto(dc, et, re, fe, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        } else {                         /* fuente de respaldo más ancha: en dos líneas */
            int h = AltoTexto(dc, et, re.right - re.left, fe);
            re.top += (re.bottom - re.top - h) / 2;
            Texto(dc, et, re, fe, ui.t.texto, DT_WORDBREAK | DT_LEFT);
        }
        PintarMarcoEdit(dc, ui.hEditLlave, rcMarcoLlave);
    }

    /* Nota inferior */
    WCHAR nota[160];
    if (g.rendiciones[n] > 0)
        StringCchPrintfW(nota, 160, L"intentos en este nivel: %d  \x00B7  llaves nuevas: %d", g.errores[n],
                         g.rendiciones[n]);
    else
        StringCchPrintfW(nota, 160, L"intentos en este nivel: %d", g.errores[n]);
    Texto(dc, nota, R(36, 606, 828, 28), ui.fChico, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
}

static void PintarFinal(HDC dc)
{
    WCHAR t[200];
    PintarHeader(dc, L"resultados", g.nombre);
    StringCchPrintfW(t, 200, L"¡terminaste, %ls!", g.nombre);
    Texto(dc, t, R(36, 140, 828, 48), ui.fH1, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

    /* Calificación en un bloque invertido */
    RECT bloque = R(36, 204, 220, 220);
    Rect(dc, bloque, ui.t.texto);
    StringCchPrintfW(t, 200, L"%d", g.calificacion);
    RECT rn = bloque;
    rn.bottom -= S(40);
    Texto(dc, t, rn, ui.fNota, ui.t.fondo, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    RECT rd = { bloque.left, bloque.bottom - S(56), bloque.right, bloque.bottom - S(20) };
    Texto(dc, L"de 10", rd, ui.fH3, ui.t.fondo, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    Texto(dc, L"calificación", R(36, 430, 220, 32), ui.fH3, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);

    /* Errores por nivel */
    Texto(dc, L"errores por nivel", R(290, 200, 574, 32), ui.fH3, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    for (int i = 0; i < NUM_NIVELES; i++) {
        int col = i % 5, fila = i / 5;
        RECT c = R(290 + col * 117, 238 + fila * 88, 106, 78);
        Caja(dc, c, ui.t.fondo, ui.t.texto, S(3));
        StringCchPrintfW(t, 200, L"nivel %d", i + 1);
        RECT r1 = { c.left, c.top + S(5), c.right, c.top + S(26) };
        Texto(dc, t, r1, ui.fChico, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        StringCchPrintfW(t, 200, L"%d", g.errores[i]);
        RECT r2 = { c.left, c.top + S(22), c.right, c.bottom - (g.rendiciones[i] ? S(18) : S(4)) };
        Texto(dc, t, r2, ui.fH2, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        if (g.rendiciones[i]) {
            StringCchPrintfW(t, 200, L"+%d llave%ls nueva%ls", g.rendiciones[i],
                             g.rendiciones[i] > 1 ? L"s" : L"", g.rendiciones[i] > 1 ? L"s" : L"");
            RECT r3 = { c.left, c.bottom - S(24), c.right, c.bottom - S(5) };
            Texto(dc, t, r3, ui.fChico, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        }
    }

    /* Código de verificación */
    RECT caja = R(290, 426, 574, 104);
    Caja(dc, caja, ui.t.fondo, ui.t.acento, S(5));
    RECT e1 = { caja.left + S(22), caja.top + S(12), caja.right - S(22), caja.top + S(38) };
    Texto(dc, L"código de verificación", e1, ui.fTextoB, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    WCHAR fecha[32];
    StringCchPrintfW(fecha, 32, L"fecha: %02u/%02u/%04u", (unsigned)g.fechaFinal.wDay,
                     (unsigned)g.fechaFinal.wMonth, (unsigned)g.fechaFinal.wYear);
    Texto(dc, fecha, e1, ui.fTextoB, ui.t.texto, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    RECT e2 = { caja.left + S(22), caja.top + S(38), caja.right - S(22), caja.bottom - S(8) };
    HGDIOBJ v = SelectObject(dc, ui.fCodigo);
    int espacio = SetTextCharacterExtra(dc, S(8));
    SetTextColor(dc, ui.t.texto);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, g.codigo, -1, &e2, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    SetTextCharacterExtra(dc, espacio);
    SelectObject(dc, v);

    Texto(dc, L"muéstrale esta pantalla a tu maestra o maestro.", R(290, 538, 574, 32), ui.fTextoB, ui.t.texto,
          DT_SINGLELINE | DT_VCENTER | DT_LEFT);
}

void Ui_Pintar(HWND hwnd, HDC hdc)
{
    RECT cli;
    GetClientRect(hwnd, &cli);
    HDC dc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, cli.right, cli.bottom);
    HGDIOBJ vb = SelectObject(dc, bmp);
    Rect(dc, cli, ui.t.fondo);
    if (g.pantalla == PANT_INICIO) PintarInicio(dc);
    else if (g.pantalla == PANT_JUEGO) PintarJuego(dc);
    else PintarFinal(dc);
    BitBlt(hdc, 0, 0, cli.right, cli.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, vb);
    DeleteObject(bmp);
    DeleteDC(dc);
}

/* ================= Botón RainBW (owner-draw) =================
   Borde de 5px en color acento, fondo y texto de la página. Hover: borde color texto.
   Deshabilitado: borde y texto grises. Foco: contorno de 2px en acento, separado 2px. */
void Ui_DibujarBoton(const DRAWITEMSTRUCT *di)
{
    int w = di->rcItem.right - di->rcItem.left, h = di->rcItem.bottom - di->rcItem.top;
    HDC dc = CreateCompatibleDC(di->hDC);
    HBITMAP bmp = CreateCompatibleBitmap(di->hDC, w, h);
    HGDIOBJ vb = SelectObject(dc, bmp);
    BOOL invertido = GetWindowLongPtrW(di->hwndItem, GWLP_USERDATA) != 0;
    RECT r = { 0, 0, w, h };
    Rect(dc, r, invertido ? ui.t.texto : ui.t.fondo);       /* banda exterior = lo que hay detrás */

    BOOL deshab = (di->itemState & ODS_DISABLED) != 0;
    BOOL pulsado = (di->itemState & ODS_SELECTED) != 0;
    BOOL encima = ui.hover == di->hwndItem;
    BOOL foco = (di->itemState & ODS_FOCUS) && !(di->itemState & ODS_NOFOCUSRECT);
    int m = S(MARGEN_BOTON);
    if (m * 2 >= w || m * 2 >= h) m = 0;
    RECT cuerpo = { m, m, w - m, h - m };
    COLORREF borde = deshab ? ui.t.deshab : (encima || pulsado) ? ui.t.texto : ui.t.acento;
    COLORREF tinta = deshab ? ui.t.deshab : ui.t.texto;
    Caja(dc, cuerpo, ui.t.fondo, borde, S(5));
    if (foco && !deshab && m) Marco(dc, r, ui.t.acento, S(2));
    WCHAR t[64];
    GetWindowTextW(di->hwndItem, t, 64);
    if (pulsado) OffsetRect(&cuerpo, 0, S(1));
    Texto(dc, t, cuerpo, ui.fBoton, tinta, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    BitBlt(di->hDC, di->rcItem.left, di->rcItem.top, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, vb);
    DeleteObject(bmp);
    DeleteDC(dc);
}

HBRUSH Ui_ColorEdit(HDC hdc)
{
    SetTextColor(hdc, ui.t.texto);
    SetBkColor(hdc, ui.t.fondo);
    return ui.brFondo;
}

void Ui_Liberar(void)
{
    BorrarFuentes();
    if (ui.brFondo) { DeleteObject(ui.brFondo); ui.brFondo = NULL; }
}
