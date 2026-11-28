/* niveles.c - Crea los archivos de cada nivel y revisa lo que entrega el alumno */
#include "app.h"

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define SEP  L" \x203A "            /* separador de "migas":  Documentos › Escuela */

/* ---------- Carpetas básicas (rutas reales vía SHGetKnownFolderPath) ---------- */
enum { CB_DOCUMENTOS, CB_DESCARGAS, CB_IMAGENES, CB_MUSICA, CB_VIDEOS, CB_ESCRITORIO, CB_TOTAL };

typedef struct {
    const KNOWNFOLDERID *id;
    const WCHAR *nombreRespaldo;
    WCHAR ruta[RUTA];
    WCHAR nombre[64];          /* nombre que muestra el Explorador ("Documentos") */
    BOOL  ok;                  /* existe y se puede usar */
    BOOL  fija;                /* está en un disco local (tiene papelera) */
} CarpetaBase;

static CarpetaBase g_base[CB_TOTAL] = {
    { &FOLDERID_Documents, L"Documentos", L"", L"", FALSE, FALSE },
    { &FOLDERID_Downloads, L"Descargas",  L"", L"", FALSE, FALSE },
    { &FOLDERID_Pictures,  L"Imágenes",   L"", L"", FALSE, FALSE },
    { &FOLDERID_Music,     L"Música",     L"", L"", FALSE, FALSE },
    { &FOLDERID_Videos,    L"Videos",     L"", L"", FALSE, FALSE },
    { &FOLDERID_Desktop,   L"Escritorio", L"", L"", FALSE, FALSE },
};

/* ---------- Nombres creíbles ---------- */
/* Archivos: solo minúsculas, guion bajo y sin acentos (fáciles de buscar y escribir) */
static const WCHAR *k_archivos[] = {
    L"llave_tarea", L"llave_secreta", L"llave_proyecto", L"llave_viaje", L"llave_examen",
    L"llave_maestra", L"llave_cofre", L"llave_casillero", L"llave_bodega", L"llave_laboratorio",
    L"llave_biblioteca", L"llave_tesoro", L"llave_mochila", L"llave_club", L"llave_museo",
    L"llave_feria", L"llave_salon", L"llave_gimnasio", L"llave_diario", L"llave_bicicleta",
    L"llave_taller", L"llave_concierto", L"llave_campamento", L"llave_torneo", L"llave_azotea",
    L"llave_jardin", L"llave_cocina", L"llave_garage"
};
/* Nivel 6 (buscador): nombres más largos y únicos */
static const WCHAR *k_especiales[] = {
    L"llave_tesoro_pirata", L"llave_cofre_dorado", L"llave_puerta_azul", L"llave_caja_fuerte",
    L"llave_nave_espacial", L"llave_castillo_viejo", L"llave_cueva_secreta", L"llave_robot_perdido",
    L"llave_mapa_antiguo", L"llave_isla_escondida", L"llave_faro_abandonado", L"llave_templo_maya"
};

/* Carpetas de primer nivel, según la carpeta básica */
static const WCHAR *k_sub_doc[]  = { L"Escuela", L"Proyectos", L"Tareas", L"Apuntes", L"Feria de ciencias",
                                     L"Exposiciones", L"Club de robótica", L"Trabajos en equipo" };
static const WCHAR *k_sub_desc[] = { L"Instaladores", L"PDFs", L"Tareas descargadas", L"Archivos comprimidos",
                                     L"Varios", L"Para imprimir", L"Material de clase" };
static const WCHAR *k_sub_img[]  = { L"Viaje 2024", L"Fotos del celular", L"Cumpleaños", L"Excursión al museo",
                                     L"Fondos de pantalla", L"Navidad 2023", L"Mascotas" };
static const WCHAR *k_sub_mus[]  = { L"Playlist", L"Ensayos de la banda", L"Karaoke", L"Clase de música",
                                     L"Favoritas", L"Podcasts" };
static const WCHAR *k_sub_vid[]  = { L"Tutoriales", L"Grabaciones", L"Videos de la familia", L"Proyecto final",
                                     L"Clips", L"Capturas de juegos" };
static const WCHAR *k_sub_esc[]  = { L"Cosas", L"Pendientes", L"Tareas", L"Proyectos", L"Escuela",
                                     L"Para revisar" };
/* Carpetas internas genéricas */
static const WCHAR *k_sub_gen[]  = { L"Primer bimestre", L"Segundo bimestre", L"Tercer bimestre", L"Ciencias",
                                     L"Historia", L"Matemáticas", L"Español", L"Inglés", L"Geografía",
                                     L"Borradores", L"Final", L"Versiones", L"Viejo", L"2023", L"2024", L"2025",
                                     L"Equipo 3", L"Respaldo", L"Fotos", L"Notas", L"Ideas", L"Importante",
                                     L"Revisar", L"Semana 5", L"Personal", L"Otros" };

typedef struct { const WCHAR **v; int n; } Lista;

static Lista ListaDe(int base)
{
    switch (base) {
    case CB_DOCUMENTOS: return (Lista){ k_sub_doc,  N(k_sub_doc)  };
    case CB_DESCARGAS:  return (Lista){ k_sub_desc, N(k_sub_desc) };
    case CB_IMAGENES:   return (Lista){ k_sub_img,  N(k_sub_img)  };
    case CB_MUSICA:     return (Lista){ k_sub_mus,  N(k_sub_mus)  };
    case CB_VIDEOS:     return (Lista){ k_sub_vid,  N(k_sub_vid)  };
    default:            return (Lista){ k_sub_esc,  N(k_sub_esc)  };
    }
}
static const Lista LISTA_GEN = { k_sub_gen, N(k_sub_gen) };

static const WCHAR *k_titulos[NUM_NIVELES] = {
    L"primeros pasos", L"nombres parecidos", L"dentro de una carpeta", L"carpetas dentro de carpetas",
    L"sigue la ruta", L"usa el buscador", L"el más reciente", L"archivo oculto",
    L"extensiones escondidas", L"la papelera de reciclaje"
};

const WCHAR *Nivel_Titulo(int nivel)
{
    return (nivel >= 1 && nivel <= NUM_NIVELES) ? k_titulos[nivel - 1] : L"";
}

/* ================= Inicialización ================= */

BOOL Niveles_Init(void)
{
    int disponibles = 0;
    for (int i = 0; i < CB_TOTAL; i++) {
        CarpetaBase *b = &g_base[i];
        PWSTR p = NULL;
        b->ok = FALSE;
        if (SUCCEEDED(SHGetKnownFolderPath(b->id, 0, NULL, &p)) && p) {
            if (wcslen(p) < MAX_PATH - 120) {
                Cad_Copiar(b->ruta, RUTA, p);
                DWORD at = GetFileAttributesW(b->ruta);
                b->ok = (at != INVALID_FILE_ATTRIBUTES) && (at & FILE_ATTRIBUTE_DIRECTORY);
            }
            CoTaskMemFree(p);
        }
        /* Nombre tal como lo muestra el Explorador (ya traducido) */
        Cad_Copiar(b->nombre, 64, b->nombreRespaldo);
        IShellItem *item = NULL;
        if (SUCCEEDED(SHGetKnownFolderItem(b->id, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&item))) {
            PWSTR nom = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &nom)) && nom) {
                if (nom[0] && wcslen(nom) < 60 && !wcschr(nom, L'*')) Cad_Copiar(b->nombre, 64, nom);
                CoTaskMemFree(nom);
            }
            IShellItem_Release(item);
        }
        /* ¿Disco local? (la papelera no existe en unidades de red) */
        if (b->ok) {
            WCHAR raiz[RUTA];
            b->fija = GetVolumePathNameW(b->ruta, raiz, RUTA) && GetDriveTypeW(raiz) == DRIVE_FIXED;
            disponibles++;
        }
    }
    return disponibles > 0;
}

/* ================= Ayudantes para crear archivos y carpetas ================= */

static BOOL Unir(WCHAR *out, const WCHAR *carpeta, const WCHAR *nombre)
{
    return SUCCEEDED(StringCchPrintfW(out, RUTA, L"%ls\\%ls", carpeta, nombre)) && wcslen(out) < MAX_PATH - 1;
}

/* Crea un archivo NUEVO (nunca sobrescribe) con el texto de la llave y lo anota en el manifiesto */
static BOOL CrearArchivoLlave(const WCHAR *carpeta, const WCHAR *nombre, const WCHAR *llave,
                              DWORD atributos, WCHAR tipo, WCHAR *rutaOut)
{
    WCHAR ruta[RUTA];
    char contenido[96];
    DWORD escritos = 0;
    if (!Unir(ruta, carpeta, nombre)) return FALSE;
    if (tipo == L'P' && Manifiesto_Contiene(ruta)) return FALSE;   /* nombre usado antes en la papelera */
    HANDLE h = CreateFileW(ruta, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                           atributos ? atributos : FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    Manifiesto_Agregar(tipo, ruta);
    int n = 0;
    const char *pre = "Encontraste la llave! Copiala: ";
    while (pre[n]) { contenido[n] = pre[n]; n++; }
    for (int i = 0; i < LLAVE_LEN; i++) contenido[n++] = (char)llave[i];
    contenido[n++] = '\r'; contenido[n++] = '\n';
    BOOL ok = WriteFile(h, contenido, (DWORD)n, &escritos, NULL) && escritos == (DWORD)n;
    CloseHandle(h);
    if (!ok) {
        SetFileAttributesW(ruta, FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(ruta);
        return FALSE;
    }
    if (rutaOut) Cad_Copiar(rutaOut, RUTA, ruta);
    return TRUE;
}

/* Crea una carpeta NUEVA con un nombre de la lista (si todos existen, agrega " 2", " 3"...) */
static BOOL CrearCarpeta(const WCHAR *padre, Lista l, WCHAR *rutaOut, WCHAR *nombreOut)
{
    int orden[64];
    int n = l.n < 64 ? l.n : 64;
    for (int i = 0; i < n; i++) orden[i] = i;
    Barajar(orden, n);
    for (int sufijo = 1; sufijo <= 6; sufijo++) {
        for (int i = 0; i < n; i++) {
            WCHAR nombre[MAX_PATH], ruta[RUTA];
            if (sufijo == 1) Cad_Copiar(nombre, MAX_PATH, l.v[orden[i]]);
            else StringCchPrintfW(nombre, MAX_PATH, L"%ls %d", l.v[orden[i]], sufijo);
            if (!Unir(ruta, padre, nombre) || wcslen(ruta) > MAX_PATH - 60) return FALSE;
            if (CreateDirectoryW(ruta, NULL)) {
                Manifiesto_Agregar(L'C', ruta);
                Cad_Copiar(rutaOut, RUTA, ruta);
                if (nombreOut) Cad_Copiar(nombreOut, MAX_PATH, nombre);
                return TRUE;
            }
            if (GetLastError() != ERROR_ALREADY_EXISTS) return FALSE;
        }
    }
    return FALSE;
}

/* Genera la llave real y crea el archivo con un nombre libre de la lista */
static BOOL CrearLlaveReal(Reto *r, const WCHAR *carpeta, const WCHAR **lista, int n,
                           DWORD atributos, WCHAR tipo)
{
    int orden[64];
    int m = n < 64 ? n : 64;
    for (int i = 0; i < m; i++) orden[i] = i;
    Barajar(orden, m);
    GenerarLlave(r->llave);
    for (int sufijo = 1; sufijo <= 9; sufijo++) {
        for (int i = 0; i < m; i++) {
            WCHAR nombre[MAX_PATH];
            if (sufijo == 1) StringCchPrintfW(nombre, MAX_PATH, L"%ls.txt", lista[orden[i]]);
            else StringCchPrintfW(nombre, MAX_PATH, L"%ls_%d.txt", lista[orden[i]], sufijo);
            if (CrearArchivoLlave(carpeta, nombre, r->llave, atributos, tipo, r->ruta)) {
                Cad_Copiar(r->carpeta, RUTA, carpeta);
                Cad_Copiar(r->nombreArchivo, MAX_PATH, nombre);
                return TRUE;
            }
            if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS &&
                tipo != L'P') return FALSE;
        }
    }
    return FALSE;
}

/* Crea un señuelo (llave falsa, distinta de la real) */
static BOOL CrearSenuelo(Reto *r, const WCHAR *carpeta, const WCHAR *nombre, WCHAR *rutaOut)
{
    WCHAR falsa[LLAVE_LEN + 1];
    if (r->nSenuelos >= MAX_SENUELOS) return FALSE;
    do { GenerarLlave(falsa); } while (wcscmp(falsa, r->llave) == 0);
    if (!CrearArchivoLlave(carpeta, nombre, falsa, 0, L'A', rutaOut)) return FALSE;
    Cad_Copiar(r->senuelos[r->nSenuelos++], LLAVE_LEN + 1, falsa);
    return TRUE;
}

/* Señuelos con nombres distintos al real, tomados de k_archivos */
static int SenuelosDistintos(Reto *r, const WCHAR *carpeta, int cuantos)
{
    int orden[N(k_archivos)], hechos = 0;
    for (int i = 0; i < N(k_archivos); i++) orden[i] = i;
    Barajar(orden, N(k_archivos));
    for (int i = 0; i < N(k_archivos) && hechos < cuantos; i++) {
        WCHAR nombre[MAX_PATH];
        StringCchPrintfW(nombre, MAX_PATH, L"%ls.txt", k_archivos[orden[i]]);
        if (Cad_IgualSinMayus(nombre, r->nombreArchivo)) continue;
        if (CrearSenuelo(r, carpeta, nombre, NULL)) hechos++;
    }
    return hechos;
}

/* Variante "parecida" de un nombre base (nivel 2) */
static void Variante(const WCHAR *base, int tipo, WCHAR *out)
{
    WCHAR b[MAX_PATH];
    size_t len;
    Cad_Copiar(b, MAX_PATH, base);
    len = wcslen(b);
    switch (tipo) {
    case 0:  StringCchPrintfW(out, MAX_PATH, L"%ls_2", b); break;
    case 1:  StringCchPrintfW(out, MAX_PATH, L"%ls_v2", b); break;
    case 2:  StringCchPrintfW(out, MAX_PATH, L"%ls_viejo", b); break;
    case 3:  StringCchPrintfW(out, MAX_PATH, L"%ls_copia", b); break;
    case 4:  StringCchPrintfW(out, MAX_PATH, L"%ls (1)", b); break;
    case 5:  StringCchPrintfW(out, MAX_PATH, L"copia de %ls", b); break;
    case 6:  for (WCHAR *p = b; *p; p++) if (*p == L'_') *p = L'-';
             Cad_Copiar(out, MAX_PATH, b); break;
    case 7:  for (WCHAR *p = b; *p; p++) if (*p == L'_') *p = L' ';
             Cad_Copiar(out, MAX_PATH, b); break;
    case 8:  StringCchPrintfW(out, MAX_PATH, L"llaves%ls", b + 5); break;     /* llave_x -> llaves_x */
    case 9:  StringCchPrintfW(out, MAX_PATH, L"%lss", b); break;
    case 10: StringCchPrintfW(out, MAX_PATH, L"%ls_final", b); break;
    case 11: StringCchPrintfW(out, MAX_PATH, L"%ls_borrador", b); break;
    case 12: StringCchPrintfW(out, MAX_PATH, L"nueva_%ls", b); break;
    case 13: StringCchPrintfW(out, MAX_PATH, L"%ls1", b); break;
    case 14: StringCchPrintfW(out, MAX_PATH, L"%ls_bueno", b); break;
    case 15: StringCchPrintfW(out, MAX_PATH, L"%ls_2023", b); break;
    case 16: StringCchPrintfW(out, MAX_PATH, L"%ls_respaldo", b); break;
    case 17: StringCchPrintfW(out, MAX_PATH, L"%ls_nuevo", b); break;
    case 18: StringCchPrintfW(out, MAX_PATH, L"%ls (2)", b); break;
    case 19: StringCchPrintfW(out, MAX_PATH, L"%ls_ok", b); break;
    default: { /* errores de dedo: letra repetida, faltante o intercambiada (después de "llave_") */
        size_t pos = 6 + Azar((UINT)(len > 8 ? len - 7 : 1));
        if (pos >= len - 1) pos = len - 2;
        int t = tipo % 3;
        if (t == 0) {               /* repetir */
            memmove(b + pos + 1, b + pos, (len - pos + 1) * sizeof(WCHAR));
        } else if (t == 1) {        /* quitar */
            memmove(b + pos, b + pos + 1, (len - pos) * sizeof(WCHAR));
        } else {                    /* intercambiar */
            WCHAR c = b[pos]; b[pos] = b[pos + 1]; b[pos + 1] = c;
        }
        Cad_Copiar(out, MAX_PATH, b);
    } break;
    }
}

/* ================= Árbol de carpetas (niveles 4, 5 y 6) ================= */

#define MAX_NODOS 48
typedef struct { WCHAR ruta[RUTA]; WCHAR miga[RUTA]; int prof; int hijos; } Nodo;
static Nodo g_nodos[MAX_NODOS];
static int  g_nNodos;

static int AgregarNodo(int padre, int base, Lista l)
{
    if (g_nNodos >= MAX_NODOS) return -1;
    Nodo *n = &g_nodos[g_nNodos];
    WCHAR nombre[MAX_PATH];
    const WCHAR *rutaPadre = (padre < 0) ? g_base[base].ruta : g_nodos[padre].ruta;
    if (!CrearCarpeta(rutaPadre, l, n->ruta, nombre)) return -1;
    StringCchPrintfW(n->miga, RUTA, L"%ls" SEP L"%ls",
                     (padre < 0) ? g_base[base].nombre : g_nodos[padre].miga, nombre);
    n->prof = (padre < 0) ? 1 : g_nodos[padre].prof + 1;
    n->hijos = 0;
    if (padre >= 0) g_nodos[padre].hijos++;
    return g_nNodos++;
}

/* 3 carpetas arriba, 2 adentro de cada una y a veces 1-2 más adentro */
static BOOL CrearArbol(int base)
{
    g_nNodos = 0;
    for (int t = 0; t < 3; t++) {
        int a = AgregarNodo(-1, base, ListaDe(base));
        if (a < 0) return FALSE;
        for (int c = 0; c < 2; c++) {
            int b = AgregarNodo(a, base, LISTA_GEN);
            if (b < 0) return FALSE;
            int nietos = (int)Azar(3);
            for (int k = 0; k < nietos; k++)
                if (AgregarNodo(b, base, LISTA_GEN) < 0) return FALSE;
        }
    }
    return TRUE;
}

/* Elige una hoja con profundidad >= minProf (o crea una si no hay) */
static int ElegirHoja(int base, int minProf)
{
    int cand[MAX_NODOS], n = 0;
    for (int i = 0; i < g_nNodos; i++)
        if (g_nodos[i].hijos == 0 && g_nodos[i].prof >= minProf) cand[n++] = i;
    if (n > 0) return cand[Azar((UINT)n)];
    /* No hubo: baja un nivel más desde una hoja cualquiera */
    for (int i = 0; i < g_nNodos; i++) if (g_nodos[i].hijos == 0) cand[n++] = i;
    if (n == 0) return -1;
    int h = cand[Azar((UINT)n)];
    while (h >= 0 && g_nodos[h].prof < minProf) h = AgregarNodo(h, base, LISTA_GEN);
    return h;
}

/* Pone señuelos con otros nombres en algunas hojas distintas a la elegida */
static void SenuelosEnHojas(Reto *r, int elegida, int cuantos)
{
    int cand[MAX_NODOS], n = 0;
    for (int i = 0; i < g_nNodos; i++)
        if (i != elegida && g_nodos[i].hijos == 0) cand[n++] = i;
    Barajar(cand, n);
    for (int i = 0; i < n && i < cuantos; i++) SenuelosDistintos(r, g_nodos[cand[i]].ruta, 1);
}

/* ================= Los 10 niveles ================= */

/* Nivel 1: carpeta básica, nombre exacto */
static BOOL Gen1(Reto *r, int b)
{
    if (!CrearLlaveReal(r, g_base[b].ruta, k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    StringCchPrintfW(r->pista, TEXTO_PISTA, L"está en *%ls* y se llama *%ls*", g_base[b].nombre, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"abre el *explorador de archivos* y entra a *%ls*.\nruta: %ls", g_base[b].nombre, r->carpeta);
    return TRUE;
}

/* Nivel 2: carpeta básica + 15-20 señuelos con nombres parecidos */
static BOOL Gen2(Reto *r, int b)
{
    if (!CrearLlaveReal(r, g_base[b].ruta, k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    WCHAR base[MAX_PATH];
    Cad_Copiar(base, MAX_PATH, r->nombreArchivo);
    PathRemoveExtensionW(base);
    int meta = AzarRango(15, 20), hechos = 0;
    int tipos[29];
    for (int i = 0; i < 29; i++) tipos[i] = i;
    Barajar(tipos, 29);
    for (int i = 0; i < 29 * 2 && hechos < meta; i++) {
        WCHAR var[MAX_PATH], nombre[MAX_PATH];
        Variante(base, (i < 29) ? tipos[i] : 20 + (int)Azar(9), var);
        StringCchPrintfW(nombre, MAX_PATH, L"%ls.txt", var);
        if (Cad_IgualSinMayus(nombre, r->nombreArchivo)) continue;
        if (CrearSenuelo(r, g_base[b].ruta, nombre, NULL)) hechos++;
    }
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"está en *%ls* y se llama *%ls*\nojo: hay muchos archivos con nombres parecidos.",
        g_base[b].nombre, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"compara el nombre *letra por letra*. tip: en *vista* elige *detalles* para leerlos mejor.\nruta: %ls",
        r->carpeta);
    return hechos >= 10;
}

/* Nivel 3: una subcarpeta adentro */
static BOOL Gen3(Reto *r, int b)
{
    WCHAR subs[5][RUTA], nombres[5][MAX_PATH];
    int n = 0;
    for (int i = 0; i < 5; i++)
        if (CrearCarpeta(g_base[b].ruta, ListaDe(b), subs[n], nombres[n])) n++;
    if (n < 2) return FALSE;
    int k = (int)Azar((UINT)n);
    if (!CrearLlaveReal(r, subs[k], k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    for (int i = 0, puestos = 0; i < n && puestos < 2; i++)
        if (i != k && SenuelosDistintos(r, subs[i], 1)) puestos++;
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"está en alguna *subcarpeta* de *%ls* y se llama *%ls*", g_base[b].nombre, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"entra a *%ls" SEP L"%ls*\nruta: %ls", g_base[b].nombre, nombres[k], r->carpeta);
    return TRUE;
}

/* Nivel 4: subcarpetas de 2-3 niveles; solo se dice la carpeta raíz */
static BOOL Gen4(Reto *r, int b)
{
    if (!CrearArbol(b)) return FALSE;
    int h = ElegirHoja(b, 2);
    if (h < 0 || !CrearLlaveReal(r, g_nodos[h].ruta, k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    SenuelosEnHojas(r, h, 3);
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"está en *%ls*, escondido dentro de *varias carpetas*, y se llama *%ls*",
        g_base[b].nombre, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA, L"entra a *%ls*\nruta: %ls", g_nodos[h].miga, r->carpeta);
    return TRUE;
}

/* Nivel 5: se muestra la ruta completa */
static BOOL Gen5(Reto *r, int b)
{
    if (!CrearArbol(b)) return FALSE;
    int h = ElegirHoja(b, 3);
    if (h < 0 || !CrearLlaveReal(r, g_nodos[h].ruta, k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    SenuelosEnHojas(r, h, 3);
    Cad_Copiar(r->rutaCopiable, RUTA, r->carpeta);
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"ve a esta ruta: *%ls*\nahí está *%ls*", r->ruta, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"copia la ruta, haz clic en la *barra de direcciones* del explorador (o presiona *ctrl+l*), "
        L"pégala con *ctrl+v* y presiona *enter*.\ncarpeta: *%ls*", g_nodos[h].miga);
    return TRUE;
}

/* Nivel 6: solo el nombre; carpeta profunda; usar el buscador */
static BOOL Gen6(Reto *r, int b)
{
    if (!CrearArbol(b)) return FALSE;
    int h = ElegirHoja(b, 3);
    if (h >= 0) h = AgregarNodo(h, b, LISTA_GEN);       /* un nivel más profundo */
    if (h < 0 || !CrearLlaveReal(r, g_nodos[h].ruta, k_especiales, N(k_especiales), 0, L'A')) return FALSE;
    SenuelosEnHojas(r, h, 2);
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"no sé en qué carpeta quedó. solo sé que se llama *%ls*\n"
        L"usa el *cuadro de búsqueda* del explorador.", r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"busca desde *este equipo* o desde tu carpeta de usuario (si no aparece, espera unos segundos). "
        L"está en *%ls*\nruta: %ls", g_nodos[h].miga, r->carpeta);
    return TRUE;
}

/* Nivel 7: el archivo más reciente de Descargas; 20+ señuelos con fechas anteriores */
static BOOL PonerFecha(const WCHAR *ruta, ULONGLONG minutosAtras)
{
    FILETIME ahora, ft;
    ULARGE_INTEGER u;
    GetSystemTimeAsFileTime(&ahora);
    u.LowPart = ahora.dwLowDateTime;
    u.HighPart = ahora.dwHighDateTime;
    u.QuadPart -= minutosAtras * 60ULL * 10000000ULL;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    HANDLE h = CreateFileW(ruta, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ok = SetFileTime(h, &ft, &ft, &ft);
    CloseHandle(h);
    return ok;
}

static BOOL Gen7(Reto *r, int b)
{
    int meta = AzarRango(21, 25), hechos = 0;
    int orden[N(k_archivos)];
    for (int i = 0; i < N(k_archivos); i++) orden[i] = i;
    Barajar(orden, N(k_archivos));
    /* Primero los señuelos (más viejos), luego la llave real (ahora) */
    for (int i = 0; i < N(k_archivos) * 2 && hechos < meta; i++) {
        WCHAR nombre[MAX_PATH], ruta[RUTA];
        if (i < N(k_archivos)) StringCchPrintfW(nombre, MAX_PATH, L"%ls.txt", k_archivos[orden[i]]);
        else StringCchPrintfW(nombre, MAX_PATH, L"%ls_2.txt", k_archivos[orden[i - N(k_archivos)]]);
        if (!CrearSenuelo(r, g_base[b].ruta, nombre, ruta)) continue;
        /* entre 8 minutos y 40 días atrás; algunos son de hoy */
        ULONGLONG min = (hechos % 3 == 0) ? (ULONGLONG)AzarRango(8, 300) : (ULONGLONG)AzarRango(60 * 24, 60 * 24 * 40);
        PonerFecha(ruta, min);
        hechos++;
    }
    if (hechos < 15) return FALSE;
    /* La real no puede llamarse igual que un señuelo: CREATE_NEW lo garantiza */
    if (!CrearLlaveReal(r, g_base[b].ruta, k_archivos, N(k_archivos), 0, L'A')) return FALSE;
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"es el archivo *más reciente* de *%ls*\nno sé su nombre, pero es el último que llegó.", g_base[b].nombre);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"en el explorador elige *vista* \x203A *detalles* y haz clic en la columna *fecha de modificación* "
        L"para ordenar.\nruta: %ls", r->carpeta);
    return TRUE;
}

/* Nivel 8: archivo oculto */
static BOOL Gen8(Reto *r, int b)
{
    if (!CrearLlaveReal(r, g_base[b].ruta, k_archivos, N(k_archivos), FILE_ATTRIBUTE_HIDDEN, L'A')) return FALSE;
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"está en *%ls* y se llama *%ls*\npero *no se ve a simple vista*...", g_base[b].nombre, r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"es un archivo *oculto*. en el explorador abre *vista* y activa *elementos ocultos*.\nruta: %ls",
        r->carpeta);
    return TRUE;
}

/* Nivel 9: extensiones escondidas (llave.txt real y llave.txt.jpg señuelo) */
static BOOL Gen9(Reto *r, int b)
{
    WCHAR sub[RUTA], nombreSub[MAX_PATH];
    if (!CrearCarpeta(g_base[b].ruta, ListaDe(b), sub, nombreSub)) return FALSE;  /* carpeta nueva y vacía */
    GenerarLlave(r->llave);
    if (!CrearArchivoLlave(sub, L"llave.txt", r->llave, 0, L'A', r->ruta)) return FALSE;
    Cad_Copiar(r->carpeta, RUTA, sub);
    Cad_Copiar(r->nombreArchivo, MAX_PATH, L"llave.txt");
    if (!CrearSenuelo(r, sub, L"llave.txt.jpg", r->rutaTrampa)) return FALSE;
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"en *%ls" SEP L"%ls* entrega el *archivo de texto* llamado *llave.txt*\n¡fíjate bien cuál es!",
        g_base[b].nombre, nombreSub);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"windows esconde las extensiones. activa *vista* \x203A *extensiones de nombre de archivo* "
        L"para ver el nombre completo.\nruta: %ls", r->carpeta);
    return TRUE;
}

/* Manda un archivo a la papelera en silencio y comprueba que sí llegó */
static BOOL MandarAPapelera(const WCHAR *ruta)
{
    WCHAR desde[RUTA + 2], raiz[RUTA];
    SHQUERYRBINFO antes = { sizeof antes, 0, 0 }, despues = { sizeof despues, 0, 0 };
    ZeroMemory(desde, sizeof desde);
    Cad_Copiar(desde, RUTA, ruta);                       /* doble nulo al final */
    if (!GetVolumePathNameW(ruta, raiz, RUTA)) return FALSE;
    BOOL consulta = SUCCEEDED(SHQueryRecycleBinW(raiz, &antes));
    SHFILEOPSTRUCTW op;
    ZeroMemory(&op, sizeof op);
    op.wFunc = FO_DELETE;
    op.pFrom = desde;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    if (SHFileOperationW(&op) != 0 || op.fAnyOperationsAborted) return FALSE;
    if (GetFileAttributesW(ruta) != INVALID_FILE_ATTRIBUTES) return FALSE;
    if (consulta && SUCCEEDED(SHQueryRecycleBinW(raiz, &despues)))
        return despues.i64NumItems > antes.i64NumItems;   /* si no aumentó, se borró para siempre */
    return TRUE;
}

/* Nivel 10: papelera de reciclaje */
static BOOL Gen10(Reto *r, int b)
{
    if (!g_base[b].fija) return FALSE;
    if (!CrearLlaveReal(r, g_base[b].ruta, k_archivos, N(k_archivos), 0, L'P')) return FALSE;
    if (!MandarAPapelera(r->ruta)) return FALSE;
    r->enPapelera = TRUE;
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"¡ups! alguien borró *%ls* por accidente.\nbúscalo en la *papelera de reciclaje*, "
        L"*restáuralo* y entrégalo desde su lugar original.", r->nombreArchivo);
    StringCchPrintfW(r->pistaExtra, TEXTO_PISTA,
        L"abre la *papelera* desde el escritorio, haz clic derecho sobre el archivo y elige *restaurar*. "
        L"regresará a *%ls*\nruta: %ls", g_base[b].nombre, r->carpeta);
    return TRUE;
}

/* Nivel 10 sin papelera disponible (por ejemplo, carpetas en red): reto de búsqueda */
static BOOL Gen10Alterno(Reto *r, int b)
{
    if (!Gen6(r, b)) return FALSE;
    WCHAR antes[TEXTO_PISTA];
    Cad_Copiar(antes, TEXTO_PISTA, r->pista);
    StringCchPrintfW(r->pista, TEXTO_PISTA,
        L"(en esta computadora la papelera no está disponible, así que el último reto cambia.)\n%ls", antes);
    return TRUE;
}

typedef BOOL (*Generador)(Reto *, int);

BOOL Nivel_Generar(int nivel, Reto *r)
{
    static const Generador gens[NUM_NIVELES] = { Gen1, Gen2, Gen3, Gen4, Gen5, Gen6, Gen7, Gen8, Gen9, Gen10 };
    int orden[CB_TOTAL];
    if (nivel < 1 || nivel > NUM_NIVELES) return FALSE;
    for (int i = 0; i < CB_TOTAL; i++) orden[i] = i;
    Barajar(orden, CB_TOTAL);
    if (nivel == 7) {          /* Descargas primero */
        for (int i = 0; i < CB_TOTAL; i++)
            if (orden[i] == CB_DESCARGAS) { orden[i] = orden[0]; orden[0] = CB_DESCARGAS; }
    }
    for (int pasada = 0; pasada < 2; pasada++) {
        for (int i = 0; i < CB_TOTAL; i++) {
            int b = orden[i];
            if (!g_base[b].ok) continue;
            ZeroMemory(r, sizeof *r);
            r->nivel = nivel;
            Generador gen = (pasada == 0) ? gens[nivel - 1] : Gen10Alterno;
            if (gen(r, b)) return TRUE;
            Limpieza_Ejecutar();            /* deshace lo que haya quedado a medias */
        }
        if (nivel != 10) break;             /* solo el nivel 10 tiene plan B */
    }
    ZeroMemory(r, sizeof *r);
    r->nivel = nivel;
    return FALSE;
}

/* ================= Validación ================= */

static BOOL EsSenuelo(const Reto *r, const WCHAR *llave)
{
    for (int i = 0; i < r->nSenuelos; i++)
        if (wcscmp(llave, r->senuelos[i]) == 0) return TRUE;
    return FALSE;
}

Resultado Nivel_ValidarArchivo(const Reto *r, const WCHAR *ruta)
{
    WCHAR texto[2048], llave[64];
    DWORD at = GetFileAttributesW(ruta);
    if (at == INVALID_FILE_ATTRIBUTES) return R_ILEGIBLE;
    if (at & FILE_ATTRIBUTE_DIRECTORY) return R_CARPETA;
    if (!LeerTextoArchivo(ruta, texto, 2048)) return R_ILEGIBLE;
    ExtraerLlave(texto, llave, 64);
    if (!StrStrIW(texto, L"Copiala:")) llave[0] = 0;         /* no es un archivo de llave */
    BOOL mismaRuta = RutasIguales(ruta, r->ruta);
    BOOL llaveOk = llave[0] && wcscmp(llave, r->llave) == 0;
    if (mismaRuta && llaveOk) return R_CORRECTO;
    if (mismaRuta) return R_CONTENIDO;
    if (r->rutaTrampa[0] && RutasIguales(ruta, r->rutaTrampa)) return R_EXTENSION;
    if (llaveOk) return StrStrIW(ruta, L"\\$Recycle.Bin\\") ? R_PAPELERA : R_COPIA;
    if (llave[0] && EsSenuelo(r, llave)) return (r->nivel == 9) ? R_EXTENSION : R_SENUELO;
    return R_INCORRECTO;
}

Resultado Nivel_ValidarTexto(const Reto *r, const WCHAR *texto)
{
    WCHAR t[1024], llave[64];
    Cad_Copiar(t, 1024, texto);
    Cad_Recortar(t);
    if (!t[0]) return R_VACIO;
    if (PareceRuta(t)) return R_RUTA_TEXTO;
    BOOL conMarca = StrStrIW(t, L"Copiala:") != NULL || StrStrIW(t, L"Cópiala:") != NULL;
    if (!conMarca && wcslen(t) > 40) return R_VACIO;          /* texto largo que no es una llave */
    ExtraerLlave(t, llave, 64);
    if (!llave[0]) return R_VACIO;
    if (wcscmp(llave, r->llave) == 0) return R_CORRECTO;
    if (EsSenuelo(r, llave)) return (r->nivel == 9) ? R_EXTENSION : R_SENUELO;
    if (wcslen(llave) != LLAVE_LEN) return R_LONGITUD;
    return R_INCORRECTO;
}
