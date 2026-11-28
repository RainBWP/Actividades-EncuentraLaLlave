/* main.c - Punto de entrada, ventana principal, reglas del juego y modo maestro */
#include "app.h"

Juego g;

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---------- Frases rotativas (siempre en positivo; en minúsculas, como pide el diseño) ---------- */
static const WCHAR *k_exito[] = {
    L"¡excelente, la encontraste!", L"¡muy bien! esa es la llave", L"¡lo lograste, gran detective!",
    L"¡perfecto! llave correcta", L"¡increíble, la encontraste!", L"¡bien hecho! llave encontrada"
};
static const WCHAR *k_casi[] = {
    L"¡casi! sigue buscando.", L"buen intento, revisa otra vez la carpeta.", L"vas muy bien, no te rindas.",
    L"esa no es, pero ya estás cerca.", L"¡sigue intentando, tú puedes!", L"buen intento. lee otra vez la pista con calma."
};
static const WCHAR *k_senuelo[] = {
    L"¡uy, ese se parece mucho! es un señuelo: compara bien el nombre.",
    L"buen ojo, pero ese archivo es un señuelo. revisa el nombre letra por letra.",
    L"¡casi! ese es un archivo parecido. busca el que tiene el nombre exacto."
};
static const WCHAR *k_inicio[] = {
    L"¡a buscar! lee la pista con calma.", L"nueva llave escondida. ¡tú puedes!",
    L"¡vamos! abre el explorador de archivos.", L"la llave te espera. ¡a buscar!"
};

static const WCHAR *Frase(const WCHAR **v, int n, int *ultima)
{
    int i = (int)Azar((UINT)n);
    if (n > 1 && i == *ultima) i = (i + 1 + (int)Azar((UINT)(n - 1))) % n;
    *ultima = i;
    return v[i];
}
static int u_exito = -1, u_casi = -1, u_senuelo = -1, u_inicio = -1;

static void Mensaje(TipoMensaje tipo, const WCHAR *texto)
{
    g.tipoMsg = tipo;
    Cad_Copiar(g.mensaje, N(g.mensaje), texto);
    InvalidateRect(g.hwnd, NULL, FALSE);
}

/* ================= Reglas del juego ================= */

static void Refrescar(void)
{
    Ui_Distribuir();
    InvalidateRect(g.hwnd, NULL, FALSE);
}

static BOOL PuedeEntregar(void)
{
    return g.pantalla == PANT_JUEGO && !g.nivelSuperado && !g.nivelFallido;
}

/* Prepara (o vuelve a preparar) el nivel actual. nuevo = TRUE al entrar a un nivel distinto */
static void Nivel_Preparar(BOOL nuevo)
{
    HCURSOR antes = SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));
    Limpieza_Ejecutar();                    /* borra lo del intento anterior */
    g.nivelSuperado = FALSE;
    g.nivelFallido = FALSE;
    g.pistaVisible = FALSE;
    if (nuevo) g.pistaUsada = FALSE;
    SetWindowTextW(ui.hEditLlave, L"");
    if (Nivel_Generar(g.nivel, &g.reto)) {
        Mensaje(MSG_INFO, Frase(k_inicio, N(k_inicio), &u_inicio));
    } else {
        g.nivelFallido = TRUE;
        Mensaje(MSG_NINGUNO, L"");
    }
    SetCursor(antes);
    Refrescar();
    SetFocus(g.nivelFallido ? ui.hBtnSiguiente : g.hwnd);
}

static void Juego_Empezar(void)
{
    WCHAR nombre[64];
    GetWindowTextW(ui.hEditNombre, nombre, 64);
    Cad_Recortar(nombre);
    for (WCHAR *p = nombre; *p; p++) if (*p == L'|' || *p == L'*') *p = L' ';
    if (wcslen(nombre) < 2) {
        EDITBALLOONTIP bt = { sizeof bt, L"falta tu nombre", L"escribe tu nombre para empezar.", TTI_INFO };
        SendMessageW(ui.hEditNombre, EM_SHOWBALLOONTIP, 0, (LPARAM)&bt);
        SetFocus(ui.hEditNombre);
        return;
    }
    Cad_Copiar(g.nombre, N(g.nombre), nombre);
    g.calificacion = 10;
    ZeroMemory(g.errores, sizeof g.errores);
    ZeroMemory(g.rendiciones, sizeof g.rendiciones);
    g.nivel = 1;
    g.pantalla = PANT_JUEGO;
    Nivel_Preparar(TRUE);
}

static void Juego_Terminar(void)
{
    Limpieza_Ejecutar();
    GetLocalTime(&g.fechaFinal);           /* la misma fecha se muestra y se usa en el código */
    CodigoVerificacion(g.nombre, g.calificacion, &g.fechaFinal, g.codigo);
    g.pantalla = PANT_FINAL;
    Refrescar();
    SetFocus(ui.hBtnSalir);
}

void Juego_ProcesarResultado(Resultado r)
{
    if (!PuedeEntregar()) return;
    int n = g.nivel - 1;
    WCHAR t[600];

    if (r == R_CORRECTO) {
        g.nivelSuperado = TRUE;
        Mensaje(MSG_EXITO, Frase(k_exito, N(k_exito), &u_exito));
        Limpieza_Ejecutar();                /* ya no se necesitan los archivos del nivel */
        Refrescar();
        SetFocus(ui.hBtnSiguiente);
        return;
    }
    if (RESTA_PUNTO(r)) {
        g.errores[n]++;
        if (g.calificacion > 0) g.calificacion--;
    }
    switch (r) {
    case R_SENUELO:
        Cad_Copiar(t, N(t), Frase(k_senuelo, N(k_senuelo), &u_senuelo));
        break;
    case R_EXTENSION:
        Cad_Copiar(t, N(t), L"¡casi! ese archivo en realidad se llama «llave.txt.jpg» y es una imagen. "
                            L"activa vista \x203A extensiones de nombre de archivo para ver el nombre completo.");
        break;
    case R_COPIA:
        Cad_Copiar(t, N(t), L"¡la llave es correcta, pero ese archivo no está en su lugar! "
                            L"entrega el archivo original, desde la carpeta donde estaba.");
        break;
    case R_PAPELERA:
        Cad_Copiar(t, N(t), L"¡ya lo encontraste en la papelera! ahora haz clic derecho \x203A restaurar "
                            L"y entrégalo desde su lugar original.");
        break;
    case R_LONGITUD:
        StringCchPrintfW(t, N(t), L"%ls recuerda que la llave tiene 8 caracteres.",
                         Frase(k_casi, N(k_casi), &u_casi));
        break;
    case R_CONTENIDO:
        Cad_Copiar(t, N(t), L"ese es el archivo correcto, pero su contenido cambió. "
                            L"después de 3 intentos puedes pedir una llave nueva con rendirse.");
        break;
    case R_VARIOS:
        Cad_Copiar(t, N(t), L"suelta solo un archivo a la vez.");
        break;
    case R_CARPETA:
        Cad_Copiar(t, N(t), L"eso es una carpeta. ábrela y busca el archivo adentro.");
        break;
    case R_RUTA_TEXTO:
        Cad_Copiar(t, N(t), L"eso es una ruta. pégala en la barra de direcciones del explorador para llegar a la carpeta.");
        break;
    case R_VACIO:
        Cad_Copiar(t, N(t), L"no encontré una llave en lo que pegaste. copia el archivo o la llave e intenta otra vez.");
        break;
    case R_ILEGIBLE:
        Cad_Copiar(t, N(t), L"no pude abrir ese archivo. intenta otra vez.");
        break;
    default:
        Cad_Copiar(t, N(t), Frase(k_casi, N(k_casi), &u_casi));
        break;
    }
    if (RESTA_PUNTO(r) && g.errores[n] == 3)
        StringCchCatW(t, N(t), L" si quieres, ya puedes usar pista.");
    Mensaje(RESTA_PUNTO(r) ? MSG_CASI : MSG_INFO, t);
    Refrescar();
}

/* ================= Entregas: soltar, pegar y escribir ================= */

static void EntregarHDrop(HDROP h)
{
    UINT cuantos = DragQueryFileW(h, 0xFFFFFFFF, NULL, 0);
    WCHAR ruta[RUTA];
    if (cuantos > 1) Juego_ProcesarResultado(R_VARIOS);
    else if (cuantos == 1 && DragQueryFileW(h, 0, ruta, RUTA))
        Juego_ProcesarResultado(Nivel_ValidarArchivo(&g.reto, ruta));
}

/* Ctrl+V. Devuelve TRUE si lo atendimos (si el foco está en el campo de la llave y hay texto,
   se deja que el campo lo pegue normalmente). */
static BOOL Pegar(BOOL enCampo)
{
    WCHAR ruta[RUTA], texto[1024];
    UINT archivos = 0;
    BOOL hayTexto = FALSE, abierto = FALSE;
    ruta[0] = texto[0] = 0;
    for (int i = 0; i < 5 && !(abierto = OpenClipboard(g.hwnd)); i++) Sleep(30);
    if (!abierto) return FALSE;
    if (IsClipboardFormatAvailable(CF_HDROP)) {
        HDROP h = (HDROP)GetClipboardData(CF_HDROP);      /* no se libera: es del portapapeles */
        if (h) {
            archivos = DragQueryFileW(h, 0xFFFFFFFF, NULL, 0);
            if (archivos == 1 && !DragQueryFileW(h, 0, ruta, RUTA)) archivos = 0;
        }
    } else if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        HANDLE hd = GetClipboardData(CF_UNICODETEXT);
        const WCHAR *p = hd ? (const WCHAR *)GlobalLock(hd) : NULL;
        if (p) {
            Cad_Copiar(texto, N(texto), p);
            GlobalUnlock(hd);
            hayTexto = TRUE;
        }
    }
    CloseClipboard();

    if (archivos > 1) { Juego_ProcesarResultado(R_VARIOS); return TRUE; }
    if (archivos == 1) { Juego_ProcesarResultado(Nivel_ValidarArchivo(&g.reto, ruta)); return TRUE; }
    if (hayTexto) {
        if (enCampo) return FALSE;
        Juego_ProcesarResultado(Nivel_ValidarTexto(&g.reto, texto));
        return TRUE;
    }
    if (enCampo) return FALSE;
    Mensaje(MSG_INFO, L"primero copia el archivo en el explorador (clic derecho \x203A copiar, o ctrl+c) y luego pega aquí.");
    return TRUE;
}

static void Comprobar(void)
{
    WCHAR t[128];
    if (!PuedeEntregar()) return;
    GetWindowTextW(ui.hEditLlave, t, N(t));
    Cad_Recortar(t);
    if (!t[0]) {
        Mensaje(MSG_INFO, L"escribe o pega la llave en el cuadro y presiona comprobar.");
        SetFocus(ui.hEditLlave);
        return;
    }
    Juego_ProcesarResultado(Nivel_ValidarTexto(&g.reto, t));
    if (PuedeEntregar()) {
        SetFocus(ui.hEditLlave);
        SendMessageW(ui.hEditLlave, EM_SETSEL, 0, -1);
    }
}

/* ================= Modo maestro (Ctrl+Shift+M) ================= */

static BOOL CALLBACK FuenteHijo(HWND h, LPARAM l)
{
    (void)l;
    SendMessageW(h, WM_SETFONT, (WPARAM)(GetDlgCtrlID(h) == IDC_M_RESULTADO ? ui.fDlgB : ui.fDlg), TRUE);
    return TRUE;
}

static INT_PTR CALLBACK MaestroProc(HWND d, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_INITDIALOG:
        EnumChildWindows(d, FuenteHijo, 0);
        Ui_PrepararBoton(GetDlgItem(d, IDOK), FALSE);
        Ui_PrepararBoton(GetDlgItem(d, IDCANCEL), FALSE);
        SendDlgItemMessageW(d, IDC_M_NOMBRE, EM_SETLIMITTEXT, 40, 0);
        SendDlgItemMessageW(d, IDC_M_CALIF, EM_SETLIMITTEXT, 2, 0);
        SendDlgItemMessageW(d, IDC_M_CODIGO, EM_SETLIMITTEXT, 8, 0);
        if (ui.iconoChico) SendMessageW(d, WM_SETICON, ICON_SMALL, (LPARAM)ui.iconoChico);
        Ui_AplicarTema(d);
        (void)l;
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDOK: {
            WCHAR nombre[64], codigo[16], esperado[8], res[200];
            BOOL okCalif = FALSE;
            GetDlgItemTextW(d, IDC_M_NOMBRE, nombre, N(nombre));
            GetDlgItemTextW(d, IDC_M_CODIGO, codigo, N(codigo));
            Cad_Recortar(nombre);
            for (WCHAR *p = nombre; *p; p++) if (*p == L'|' || *p == L'*') *p = L' ';
            UINT calif = GetDlgItemInt(d, IDC_M_CALIF, &okCalif, FALSE);
            /* Código sin espacios y en mayúsculas */
            WCHAR limpio[16];
            int k = 0;
            for (WCHAR *p = codigo; *p && k < 15; p++) if (!iswspace(*p)) limpio[k++] = *p;
            limpio[k] = 0;
            CharUpperBuffW(limpio, (DWORD)k);
            if (!nombre[0]) Cad_Copiar(res, N(res), L"escribe el nombre tal como aparece en la pantalla del alumno.");
            else if (!okCalif || calif > 10) Cad_Copiar(res, N(res), L"la calificación debe ser un número del 0 al 10.");
            else if (k != 6) Cad_Copiar(res, N(res), L"el código tiene 6 caracteres.");
            else {
                SYSTEMTIME f;
                ZeroMemory(&f, sizeof f);
                SendDlgItemMessageW(d, IDC_M_FECHA, DTM_GETSYSTEMTIME, 0, (LPARAM)&f);
                CodigoVerificacion(nombre, (int)calif, &f, esperado);
                StringCchPrintfW(res, N(res), wcscmp(esperado, limpio) == 0
                    ? L"código válido: la calificación %u es auténtica."
                    : L"el código no coincide. revisa el nombre, la calificación (%u) y la fecha.", calif);
            }
            SetDlgItemTextW(d, IDC_M_RESULTADO, res);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(d, 0);
            return TRUE;
        }
        if (HIWORD(w) == EN_CHANGE) SetDlgItemTextW(d, IDC_M_RESULTADO, L"");
        break;
    case WM_NOTIFY:
        if (((const NMHDR *)l)->code == DTN_DATETIMECHANGE) SetDlgItemTextW(d, IDC_M_RESULTADO, L"");
        break;
    case WM_DRAWITEM:
        Ui_DibujarBoton((const DRAWITEMSTRUCT *)l);
        return TRUE;
    case WM_CTLCOLORDLG:
        return (INT_PTR)ui.brFondo;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return (INT_PTR)Ui_ColorEdit((HDC)w);
    }
    return FALSE;
}

static void AbrirModoMaestro(void)
{
    DialogBoxParamW(g.hInst, MAKEINTRESOURCEW(IDD_MAESTRO), g.hwnd, MaestroProc, 0);
}

/* ================= Ventana principal ================= */

/* Control que debe tener el foco si no hay uno guardado */
static HWND FocoPorDefecto(void)
{
    if (g.pantalla == PANT_INICIO) return ui.hEditNombre;
    if (g.pantalla == PANT_FINAL) return ui.hBtnSalir;
    if (g.nivelSuperado || g.nivelFallido) return ui.hBtnSiguiente;
    return g.hwnd;                          /* así Ctrl+V entrega directo */
}

static LRESULT CALLBACK VentanaProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    static HWND focoGuardado = NULL;
    switch (msg) {
    case WM_CREATE:
        g.hwnd = hwnd;
        Ui_CrearControles(hwnd);
        DragAcceptFiles(hwnd, TRUE);
        /* Si alguien abre la app como administrador, deja pasar el arrastre desde el Explorador */
        ChangeWindowMessageFilterEx(hwnd, WM_DROPFILES, MSGFLT_ALLOW, NULL);
        ChangeWindowMessageFilterEx(hwnd, WM_COPYDATA, MSGFLT_ALLOW, NULL);
        ChangeWindowMessageFilterEx(hwnd, 0x0049 /* WM_COPYGLOBALDATA */, MSGFLT_ALLOW, NULL);
        return 0;

    case WM_ACTIVATE:
        /* Al volver del Explorador, el foco regresa a donde estaba */
        if (LOWORD(wParam) == WA_INACTIVE) {
            HWND f = GetFocus();
            focoGuardado = (f && IsChild(hwnd, f)) ? f : NULL;
        } else if (!HIWORD(wParam)) {
            HWND f = focoGuardado;
            if (!f || !IsWindowVisible(f) || !IsWindowEnabled(f)) f = FocoPorDefecto();
            SetFocus(f);
            return 0;
        }
        break;

    case WM_SETCURSOR:                       /* botón deshabilitado: cursor "no permitido" */
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            HWND h = ChildWindowFromPointEx(hwnd, pt, CWP_SKIPINVISIBLE | CWP_SKIPTRANSPARENT);
            if (h && h != hwnd && !IsWindowEnabled(h)) {
                SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_NO));
                return TRUE;
            }
        }
        break;

    case WM_SETFOCUS:                        /* en el inicio, el foco siempre va al campo del nombre */
        if (g.pantalla == PANT_INICIO && ui.hEditNombre && IsWindowVisible(ui.hEditNombre)) {
            SetFocus(ui.hEditNombre);
            return 0;
        }
        break;

    case WM_SETTINGCHANGE:                   /* el usuario cambió entre modo claro y oscuro */
        if (lParam && Cad_IgualSinMayus((LPCWSTR)lParam, L"ImmersiveColorSet") && Ui_LeerTema())
            Ui_AplicarTema(hwnd);
        break;

    case WM_DPICHANGED:
        Ui_AjustarDpi(hwnd, HIWORD(wParam), (const RECT *)lParam);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        Ui_Pintar(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DRAWITEM:
        Ui_DibujarBoton((const DRAWITEMSTRUCT *)lParam);
        return TRUE;

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        return (LRESULT)Ui_ColorEdit((HDC)wParam);

    case WM_LBUTTONDOWN:
        SetFocus(hwnd);                          /* clic en el fondo: suelta el campo de texto */
        return 0;

    case WM_DROPFILES:
        if (PuedeEntregar()) EntregarHDrop((HDROP)wParam);
        DragFinish((HDROP)wParam);
        SetForegroundWindow(hwnd);
        return 0;

    case WM_COMMAND: {
        int id = LOWORD(wParam), cod = HIWORD(wParam);
        if (cod == EN_SETFOCUS || cod == EN_KILLFOCUS) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
        switch (id) {
        case IDOK: {                             /* Enter */
            HWND f = GetFocus();
            WCHAR clase[16] = L"";
            if (f && GetParent(f) == hwnd) GetClassNameW(f, clase, 16);
            if (Cad_IgualSinMayus(clase, L"Button")) {
                /* Los botones owner-draw no son "pushbutton" para el diálogo: se avisa directo */
                if (IsWindowEnabled(f) && IsWindowVisible(f))
                    SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(f), BN_CLICKED), (LPARAM)f);
            } else if (g.pantalla == PANT_INICIO) Juego_Empezar();
            else if (PuedeEntregar()) Comprobar();
            return 0;
        }
        case IDC_EMPEZAR:
            if (g.pantalla == PANT_INICIO) Juego_Empezar();
            return 0;
        case IDC_COMPROBAR:
            Comprobar();
            return 0;
        case IDC_PISTA:
            if (PuedeEntregar() && !g.pistaUsada && g.errores[g.nivel - 1] >= 3) {
                g.pistaUsada = TRUE;
                g.pistaVisible = TRUE;
                Mensaje(MSG_INFO, L"ahí está tu pista. ¡ánimo, ya casi!");
                Refrescar();
                SetFocus(hwnd);
            }
            return 0;
        case IDC_RENDIRSE:
            if (PuedeEntregar() && g.errores[g.nivel - 1] >= 3 &&
                MessageBoxW(hwnd, L"se restará 1 punto y la llave se esconderá en otro lugar, "
                                  L"con la misma dificultad.\n\n¿quieres una llave nueva?",
                            L"llave nueva", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
                g.rendiciones[g.nivel - 1]++;
                if (g.calificacion > 0) g.calificacion--;
                Nivel_Preparar(FALSE);
            }
            return 0;
        case IDC_SIGUIENTE:
            if (g.pantalla != PANT_JUEGO) return 0;
            if (g.nivelFallido) Nivel_Preparar(FALSE);
            else if (g.nivelSuperado) {
                if (g.nivel >= NUM_NIVELES) Juego_Terminar();
                else { g.nivel++; Nivel_Preparar(TRUE); }
            }
            return 0;
        case IDC_COPIAR:
            if (PuedeEntregar() && g.reto.rutaCopiable[0] && CopiarTextoPortapapeles(hwnd, g.reto.rutaCopiable))
                Mensaje(MSG_INFO, L"ruta copiada. en el explorador presiona ctrl+l, luego ctrl+v y enter.");
            SetFocus(hwnd);
            return 0;
        case IDC_SALIR:
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    }

    case WM_CLOSE:
        if (g.pantalla == PANT_JUEGO &&
            MessageBoxW(hwnd, L"si sales ahora se borrarán los archivos del juego y tu avance no se guardará."
                              L"\n\n¿quieres salir?", APP_TITULO,
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return 0;
        DestroyWindow(hwnd);
        return 0;

    case WM_QUERYENDSESSION:
        return TRUE;

    case WM_ENDSESSION:
        if (wParam) Limpieza_Ejecutar();
        return 0;

    case WM_DESTROY:
        Limpieza_Ejecutar();
        Ui_Liberar();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* Atajos de la ventana: Ctrl+Shift+M (maestro) y Ctrl+V (entregar) */
static BOOL PreTraducir(const MSG *m)
{
    if (m->message != WM_KEYDOWN) return FALSE;
    if (m->hwnd != g.hwnd && !IsChild(g.hwnd, m->hwnd)) return FALSE;
    BOOL ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (ctrl && shift && !alt && m->wParam == 'M') { AbrirModoMaestro(); return TRUE; }
    if (ctrl && !shift && !alt && m->wParam == 'V' && PuedeEntregar())
        return Pegar(m->hwnd == ui.hEditLlave);
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE prev, PWSTR cmd, int mostrar)
{
    (void)prev;
    (void)cmd;
    /* Una sola copia abierta (comparten el manifiesto) */
    HANDLE mutex = CreateMutexW(NULL, FALSE, L"Local\\RainBW.BuscaLaLlave");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND otra = FindWindowW(APP_CLASE, NULL);
        if (otra) { ShowWindow(otra, SW_RESTORE); SetForegroundWindow(otra); }
        CloseHandle(mutex);
        return 0;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES | ICC_DATE_CLASSES };
    InitCommonControlsEx(&icc);
    g.hInst = hInst;
    Ui_CargarFuentesEmpotradas(hInst);

    if (!Manifiesto_Init()) {
        MessageBoxW(NULL, L"no pude preparar la carpeta de trabajo en %LOCALAPPDATA%.", APP_TITULO, MB_ICONINFORMATION);
        return 1;
    }
    Limpieza_Ejecutar();                    /* por si la app se cerró de golpe la vez pasada */
    if (!Niveles_Init()) {
        MessageBoxW(NULL, L"no encontré las carpetas documentos, descargas, imágenes, etc.", APP_TITULO,
                    MB_ICONINFORMATION);
        return 1;
    }
    g.pantalla = PANT_INICIO;
    g.calificacion = 10;
    g.nivel = 1;

    ui.icono = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    ui.iconoChico = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = VentanaProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon = ui.icono;
    wc.hIconSm = ui.iconoChico;
    wc.lpszClassName = APP_CLASE;
    if (!RegisterClassExW(&wc)) return 1;

    HWND hwnd = CreateWindowExW(0, APP_CLASE, APP_TITULO, ESTILO_VENTANA, CW_USEDEFAULT, CW_USEDEFAULT,
                                900, 640, NULL, NULL, hInst, NULL);
    if (!hwnd) return 1;
    Ui_AplicarTema(hwnd);
    Ui_AjustarDpi(hwnd, 0, NULL);
    Ui_Distribuir();
    ShowWindow(hwnd, mostrar);
    UpdateWindow(hwnd);
    SetFocus(ui.hEditNombre);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (PreTraducir(&msg)) continue;
        if (IsDialogMessageW(hwnd, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return (int)msg.wParam;
}
