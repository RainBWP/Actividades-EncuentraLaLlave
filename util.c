/* util.c - Utilidades: azar, MD5, cadenas, rutas, manifiesto y limpieza */
#include "app.h"

/* Sal secreta del código de verificación (no la cambies entre versiones del salón) */
static const WCHAR SAL_SECRETA[] = L"RainBW-BuscaLaLlave-7Q2x!salon";

/* Marca que llevan TODOS los archivos que crea la app */
static const WCHAR MARCA_ARCHIVO[] = L"Encontraste la llave!";

/* ================= Azar (BCryptGenRandom) ================= */

void Azar_Bytes(void *buf, ULONG n)
{
    if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, (PUCHAR)buf, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
        /* Respaldo muy improbable: xorshift sembrado con el reloj */
        static ULONGLONG x = 0;
        if (!x) x = GetTickCount64() ^ ((ULONGLONG)GetCurrentProcessId() << 32) ^ 0x9E3779B97F4A7C15ULL;
        for (ULONG i = 0; i < n; i++) {
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            ((BYTE *)buf)[i] = (BYTE)x;
        }
    }
}

UINT Azar(UINT n)
{
    if (n <= 1) return 0;
    UINT limite = 0xFFFFFFFFu - (0xFFFFFFFFu % n);   /* evita sesgo */
    UINT r;
    do { Azar_Bytes(&r, sizeof r); } while (r >= limite);
    return r % n;
}

int AzarRango(int a, int b)
{
    return (b <= a) ? a : a + (int)Azar((UINT)(b - a + 1));
}

void Barajar(int *v, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = (int)Azar((UINT)(i + 1));
        int t = v[i]; v[i] = v[j]; v[j] = t;
    }
}

/* ================= MD5 (BCrypt) ================= */

static BOOL Md5Bytes(const BYTE *datos, ULONG n, BYTE dig[16])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    BOOL ok = FALSE;
    if (BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_MD5_ALGORITHM, NULL, 0))) {
        if (BCRYPT_SUCCESS(BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0))) {
            if (BCRYPT_SUCCESS(BCryptHashData(h, (PUCHAR)datos, n, 0)) &&
                BCRYPT_SUCCESS(BCryptFinishHash(h, dig, 16, 0)))
                ok = TRUE;
            BCryptDestroyHash(h);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return ok;
}

/* MD5 del texto (codificado en UTF-8) como 32 dígitos hex en MAYÚSCULAS */
BOOL Md5TextoHex(const WCHAR *texto, WCHAR hex[33])
{
    static const WCHAR dig16[] = L"0123456789ABCDEF";
    char utf8[2048];
    int n = WideCharToMultiByte(CP_UTF8, 0, texto, -1, utf8, sizeof utf8, NULL, NULL);
    BYTE d[16];
    hex[0] = 0;
    if (n <= 0 || !Md5Bytes((const BYTE *)utf8, (ULONG)(n - 1), d)) return FALSE;
    for (int i = 0; i < 16; i++) {
        hex[i * 2]     = dig16[d[i] >> 4];
        hex[i * 2 + 1] = dig16[d[i] & 15];
    }
    hex[32] = 0;
    return TRUE;
}

/* Llave = primeros 8 hex de MD5(palabra aleatoria + sal aleatoria) */
void GenerarLlave(WCHAR llave[LLAVE_LEN + 1])
{
    static const WCHAR *palabras[] = {
        L"cometa", L"tigre", L"volcan", L"brujula", L"galaxia", L"cactus", L"jaguar",
        L"pirata", L"robot", L"tesoro", L"faro", L"ajolote", L"mariposa", L"tormenta",
        L"castillo", L"dragon", L"planeta", L"cohete", L"quetzal", L"pinguino", L"meteoro",
        L"laberinto", L"aurora", L"canoa", L"ballena", L"girasol", L"tucan", L"iguana"
    };
    BYTE sal[16];
    WCHAR texto[96], hex[33];
    Azar_Bytes(sal, sizeof sal);
    int n = (int)(sizeof palabras / sizeof palabras[0]);
    StringCchPrintfW(texto, 96, L"%ls-", palabras[Azar((UINT)n)]);
    size_t len = wcslen(texto);
    for (int i = 0; i < 16 && len + 2 < 96; i++) {
        texto[len++] = L"0123456789abcdef"[sal[i] >> 4];
        texto[len++] = L"0123456789abcdef"[sal[i] & 15];
    }
    texto[len] = 0;
    if (!Md5TextoHex(texto, hex)) {
        /* Respaldo: hex directo de la sal */
        for (int i = 0; i < 16; i++) {
            hex[i * 2]     = L"0123456789ABCDEF"[sal[i] >> 4];
            hex[i * 2 + 1] = L"0123456789ABCDEF"[sal[i] & 15];
        }
    }
    for (int i = 0; i < LLAVE_LEN; i++) llave[i] = hex[i];
    llave[LLAVE_LEN] = 0;
}

/* ================= Cadenas ================= */

void Cad_Copiar(WCHAR *dst, size_t cap, const WCHAR *src)
{
    if (!cap) return;
    StringCchCopyW(dst, cap, src ? src : L"");
}

void Cad_Recortar(WCHAR *s)
{
    size_t n = wcslen(s), ini = 0;
    while (ini < n && iswspace(s[ini])) ini++;
    while (n > ini && iswspace(s[n - 1])) n--;
    if (ini) memmove(s, s + ini, (n - ini) * sizeof(WCHAR));
    s[n - ini] = 0;
}

BOOL Cad_IgualSinMayus(const WCHAR *a, const WCHAR *b)
{
    return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}

/* Nombre canónico para el código: sin acentos, MAYÚSCULAS y un solo espacio entre palabras */
void NormalizarNombre(const WCHAR *in, WCHAR *out, size_t cap)
{
    static const WCHAR con[] = L"áàâäãÁÀÂÄÃéèêëÉÈÊËíìîïÍÌÎÏóòôöõÓÒÔÖÕúùûüÚÙÛÜñÑçÇ";
    static const WCHAR sin[] = L"aaaaaAAAAAeeeeEEEEiiiiIIIIoooooOOOOOuuuuUUUUnNcC";
    size_t k = 0;
    BOOL espacio = FALSE;
    if (!cap) return;
    for (const WCHAR *p = in; *p && k + 1 < cap; p++) {
        WCHAR c = *p;
        if (iswspace(c)) { espacio = (k > 0); continue; }
        const WCHAR *q = wcschr(con, c);
        if (q) c = sin[q - con];
        if (espacio && k + 2 < cap) out[k++] = L' ';
        espacio = FALSE;
        out[k++] = c;
    }
    out[k] = 0;
    CharUpperBuffW(out, (DWORD)k);
}

/* Código de verificación: 6 hex de MD5("NOMBRE|calif|AAAA-MM-DD|sal") */
void CodigoVerificacion(const WCHAR *nombre, int calif, const SYSTEMTIME *f, WCHAR out[8])
{
    WCHAR norm[128], buf[512], hex[33];
    NormalizarNombre(nombre, norm, 128);
    StringCchPrintfW(buf, 512, L"%ls|%d|%04u-%02u-%02u|%ls",
                     norm, calif, (unsigned)f->wYear, (unsigned)f->wMonth, (unsigned)f->wDay, SAL_SECRETA);
    if (!Md5TextoHex(buf, hex)) StringCchCopyW(hex, 33, L"000000");
    for (int i = 0; i < 6; i++) out[i] = hex[i];
    out[6] = 0;
}

/* Lee hasta 16 KB de un archivo de texto (UTF-16 con BOM, UTF-8 o ANSI) */
BOOL LeerTextoArchivo(const WCHAR *ruta, WCHAR *out, int cap)
{
    BYTE buf[16384 + 2];
    DWORD leidos = 0;
    out[0] = 0;
    HANDLE h = CreateFileW(ruta, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ok = ReadFile(h, buf, 16384, &leidos, NULL);
    CloseHandle(h);
    if (!ok) return FALSE;
    buf[leidos] = 0; buf[leidos + 1] = 0;

    int n = 0;
    if (leidos >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        n = (int)((leidos - 2) / 2);
        if (n > cap - 1) n = cap - 1;
        memcpy(out, buf + 2, (size_t)n * sizeof(WCHAR));
    } else {
        const char *p = (const char *)buf;
        int len = (int)leidos;
        if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) { p += 3; len -= 3; }
        if (len > 0) {
            n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p, len, out, cap - 1);
            if (n <= 0) n = MultiByteToWideChar(CP_ACP, 0, p, len, out, cap - 1);
            if (n < 0) n = 0;
        }
    }
    out[n] = 0;
    /* Quita caracteres nulos intermedios (archivos binarios) */
    for (int i = 0; i < n; i++) if (out[i] == 0) out[i] = L' ';
    return TRUE;
}

/* Saca la llave de un texto: lo que sigue a "Copiala:" o, si no, el texto sin espacios.
   Resultado en MAYÚSCULAS; O, I y L se cambian por 0, 1 y 1 (no existen en hexadecimal). */
void ExtraerLlave(const WCHAR *texto, WCHAR *out, size_t cap)
{
    size_t k = 0;
    const WCHAR *p = StrStrIW(texto, L"Copiala:");
    if (!p) p = StrStrIW(texto, L"Cópiala:");
    if (p) {
        p = wcschr(p, L':') + 1;
        while (*p && iswspace(*p)) p++;
        while (*p && iswalnum(*p) && k + 1 < cap) out[k++] = *p++;
    } else {
        for (p = texto; *p && k + 1 < cap; p++) {
            if (iswspace(*p) || *p == L'"' || *p == L'\'' || *p == L'.' || *p == L'-') continue;
            out[k++] = *p;
        }
    }
    out[k] = 0;
    CharUpperBuffW(out, (DWORD)k);
    for (size_t i = 0; i < k; i++) {
        if (out[i] == L'O') out[i] = L'0';
        else if (out[i] == L'I' || out[i] == L'L') out[i] = L'1';
    }
}

/* ¿El texto pegado parece una ruta (C:\..., \\servidor\...)? */
BOOL PareceRuta(const WCHAR *texto)
{
    if (wcsstr(texto, L":\\") || wcsstr(texto, L":/")) return TRUE;
    if (texto[0] == L'\\' && texto[1] == L'\\') return TRUE;
    if (texto[0] == L'"' && texto[1] && texto[2] == L':') return TRUE;
    return wcschr(texto, L'\\') != NULL;
}

/* Normaliza una ruta (completa, nombres largos, sin "\" final) */
static void NormalizarRuta(const WCHAR *in, WCHAR *out, DWORD cap)
{
    WCHAR completa[RUTA];
    DWORD n = GetFullPathNameW(in, RUTA, completa, NULL);
    if (n == 0 || n >= RUTA) Cad_Copiar(completa, RUTA, in);
    n = GetLongPathNameW(completa, out, cap);
    if (n == 0 || n >= cap) Cad_Copiar(out, cap, completa);
    size_t len = wcslen(out);
    while (len > 3 && out[len - 1] == L'\\') out[--len] = 0;
}

BOOL RutasIguales(const WCHAR *a, const WCHAR *b)
{
    WCHAR na[RUTA], nb[RUTA];
    if (!a[0] || !b[0]) return FALSE;
    NormalizarRuta(a, na, RUTA);
    NormalizarRuta(b, nb, RUTA);
    return Cad_IgualSinMayus(na, nb);
}

BOOL CopiarTextoPortapapeles(HWND hwnd, const WCHAR *texto)
{
    size_t bytes = (wcslen(texto) + 1) * sizeof(WCHAR);
    if (!OpenClipboard(hwnd)) return FALSE;
    EmptyClipboard();
    BOOL ok = FALSE;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hg) {
        void *p = GlobalLock(hg);
        if (p) {
            memcpy(p, texto, bytes);
            GlobalUnlock(hg);
            ok = SetClipboardData(CF_UNICODETEXT, hg) != NULL;
        }
        if (!ok) GlobalFree(hg);
    }
    CloseClipboard();
    return ok;
}

/* ================= Manifiesto y limpieza =================
   %LOCALAPPDATA%\BuscaLlave\manifest.txt, UTF-8, una línea por elemento:
     A|ruta  archivo creado por la app
     C|ruta  carpeta creada por la app
     P|ruta  archivo que se mandó a la papelera (nivel 10)            */

static WCHAR g_manifiesto[RUTA];

const WCHAR *Manifiesto_Ruta(void) { return g_manifiesto; }

BOOL Manifiesto_Init(void)
{
    PWSTR local = NULL;
    WCHAR dir[RUTA];
    if (FAILED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &local))) return FALSE;
    HRESULT hr = StringCchPrintfW(dir, RUTA, L"%ls\\BuscaLlave", local);
    CoTaskMemFree(local);
    if (FAILED(hr)) return FALSE;
    CreateDirectoryW(dir, NULL);   /* puede existir ya */
    return SUCCEEDED(StringCchPrintfW(g_manifiesto, RUTA, L"%ls\\manifest.txt", dir));
}

BOOL Manifiesto_Agregar(WCHAR tipo, const WCHAR *ruta)
{
    WCHAR linea[RUTA + 8];
    char utf8[RUTA * 3 + 16];
    DWORD escritos = 0;
    if (FAILED(StringCchPrintfW(linea, RUTA + 8, L"%lc|%ls\r\n", tipo, ruta))) return FALSE;
    int n = WideCharToMultiByte(CP_UTF8, 0, linea, -1, utf8, sizeof utf8, NULL, NULL);
    if (n <= 1) return FALSE;
    HANDLE h = CreateFileW(g_manifiesto, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ok = WriteFile(h, utf8, (DWORD)(n - 1), &escritos, NULL);
    CloseHandle(h);
    return ok;
}

typedef struct { WCHAR tipo; WCHAR ruta[RUTA]; BOOL quedar; } Entrada;

/* Lee el manifiesto completo. Devuelve el arreglo (liberar con HeapFree) y el número de entradas */
static Entrada *Manifiesto_Leer(int *num)
{
    *num = 0;
    HANDLE h = CreateFileW(g_manifiesto, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD tam = GetFileSize(h, NULL), leidos = 0;
    if (tam == INVALID_FILE_SIZE || tam == 0 || tam > 4 * 1024 * 1024) { CloseHandle(h); return NULL; }
    char *bytes = HeapAlloc(GetProcessHeap(), 0, tam + 1);
    WCHAR *texto = HeapAlloc(GetProcessHeap(), 0, (tam + 1) * sizeof(WCHAR));
    Entrada *e = NULL;
    if (bytes && texto && ReadFile(h, bytes, tam, &leidos, NULL)) {
        int n = MultiByteToWideChar(CP_UTF8, 0, bytes, (int)leidos, texto, (int)tam);
        texto[n > 0 ? n : 0] = 0;
        int lineas = 1;
        for (WCHAR *p = texto; *p; p++) if (*p == L'\n') lineas++;
        e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)lineas * sizeof(Entrada));
        if (e) {
            WCHAR *ctx = NULL;
            for (WCHAR *l = wcstok(texto, L"\r\n", &ctx); l; l = wcstok(NULL, L"\r\n", &ctx)) {
                if ((l[0] == L'A' || l[0] == L'C' || l[0] == L'P') && l[1] == L'|' && l[2] && *num < lineas) {
                    e[*num].tipo = l[0];
                    Cad_Copiar(e[*num].ruta, RUTA, l + 2);
                    (*num)++;
                }
            }
        }
    }
    CloseHandle(h);
    if (bytes) HeapFree(GetProcessHeap(), 0, bytes);
    if (texto) HeapFree(GetProcessHeap(), 0, texto);
    return e;
}

BOOL Manifiesto_Contiene(const WCHAR *ruta)
{
    int n = 0;
    BOOL si = FALSE;
    Entrada *e = Manifiesto_Leer(&n);
    for (int i = 0; e && i < n && !si; i++) si = Cad_IgualSinMayus(e[i].ruta, ruta);
    if (e) HeapFree(GetProcessHeap(), 0, e);
    return si;
}

/* Un archivo es "nuestro" si es pequeño y lleva la marca de la app */
static BOOL EsArchivoNuestro(const WCHAR *ruta)
{
    WIN32_FILE_ATTRIBUTE_DATA info;
    WCHAR texto[512];
    if (!GetFileAttributesExW(ruta, GetFileExInfoStandard, &info)) return FALSE;
    if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return FALSE;
    if (info.nFileSizeHigh || info.nFileSizeLow > 4096) return FALSE;
    if (!LeerTextoArchivo(ruta, texto, 512)) return FALSE;
    return StrStrIW(texto, MARCA_ARCHIVO) != NULL;
}

/* Borra solo lo que está en el manifiesto (en orden inverso) y reescribe lo que no se pudo */
int Limpieza_Ejecutar(void)
{
    int n = 0, pendientes = 0;
    Entrada *e = Manifiesto_Leer(&n);
    if (!e) {
        DeleteFileW(g_manifiesto);
        return 0;
    }
    for (int i = n - 1; i >= 0; i--) {
        DWORD at = GetFileAttributesW(e[i].ruta);
        if (at == INVALID_FILE_ATTRIBUTES) {
            /* Ya no existe. Si está en la papelera (P) se recuerda por si lo restauran después */
            e[i].quedar = (e[i].tipo == L'P');
            continue;
        }
        if (e[i].tipo == L'C') {
            if (!(at & FILE_ATTRIBUTE_DIRECTORY)) continue;          /* ya no es nuestra carpeta */
            SetFileAttributesW(e[i].ruta, FILE_ATTRIBUTE_NORMAL);    /* quita oculto/solo lectura */
            if (!RemoveDirectoryW(e[i].ruta)) e[i].quedar = TRUE;   /* no vacía: se reintenta luego */
        } else {
            if (at & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!EsArchivoNuestro(e[i].ruta)) continue;              /* nunca borrar lo ajeno */
            SetFileAttributesW(e[i].ruta, FILE_ATTRIBUTE_NORMAL);    /* primero quita el atributo oculto */
            BOOL borrado = FALSE;
            for (int intento = 0; intento < 3 && !borrado; intento++) {
                borrado = DeleteFileW(e[i].ruta);
                if (!borrado) Sleep(60);
            }
            if (!borrado) e[i].quedar = TRUE;
        }
    }
    /* Reescribe el manifiesto solo con lo pendiente */
    HANDLE h = INVALID_HANDLE_VALUE;
    for (int i = 0; i < n; i++) {
        if (!e[i].quedar) continue;
        pendientes++;
        if (h == INVALID_HANDLE_VALUE) {
            h = CreateFileW(g_manifiesto, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) break;
        }
        WCHAR linea[RUTA + 8];
        char utf8[RUTA * 3 + 16];
        DWORD escritos;
        StringCchPrintfW(linea, RUTA + 8, L"%lc|%ls\r\n", e[i].tipo, e[i].ruta);
        int m = WideCharToMultiByte(CP_UTF8, 0, linea, -1, utf8, sizeof utf8, NULL, NULL);
        if (m > 1) WriteFile(h, utf8, (DWORD)(m - 1), &escritos, NULL);
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    else if (pendientes == 0) DeleteFileW(g_manifiesto);
    HeapFree(GetProcessHeap(), 0, e);
    return pendientes;
}
