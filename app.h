/* app.h - Declaraciones compartidas de "Busca la Llave" */
#ifndef APP_H
#define APP_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00   /* Windows 10 */
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#define COBJMACROS
#define STRSAFE_NO_DEPRECATE

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <bcrypt.h>
#include <strsafe.h>
#include <wchar.h>
#include "recursos.h"

/* ---------- Constantes generales ---------- */
#define NUM_NIVELES     10
#define LLAVE_LEN       8
#define MAX_SENUELOS    40
#define RUTA            520          /* tamaño de búfer para rutas */
#define TEXTO_PISTA     1400
#define APP_CLASE       L"BuscaLaLlave.Ventana"
#define APP_TITULO      L"Busca la Llave"
#define ESTILO_VENTANA  (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN)

/* Paleta RainBW (claude.md): solo estos 4 colores */
#define RB_NEGRO     RGB(0x00, 0x00, 0x00)
#define RB_AMARILLO  RGB(0xFF, 0xE1, 0x00)
#define RB_BLANCO    RGB(0xFF, 0xFF, 0xFF)
#define RB_GRIS      RGB(0x74, 0x74, 0x74)

/* ---------- Tipos ---------- */
typedef enum { PANT_INICIO, PANT_JUEGO, PANT_FINAL } Pantalla;

typedef enum { MSG_NINGUNO, MSG_INFO, MSG_CASI, MSG_EXITO } TipoMensaje;

/* Resultado de revisar lo que entregó el alumno */
typedef enum {
    R_CORRECTO,
    /* Estos restan un punto */
    R_INCORRECTO,   /* llave o archivo equivocado */
    R_SENUELO,      /* entregó un archivo señuelo (o su llave) */
    R_EXTENSION,    /* nivel 9: entregó llave.txt.jpg */
    R_COPIA,        /* llave correcta pero el archivo no está en su lugar */
    R_PAPELERA,     /* nivel 10: lo entregó desde la papelera sin restaurar */
    R_LONGITUD,     /* texto con un número de caracteres distinto de 8 */
    R_CONTENIDO,    /* ruta correcta pero el contenido cambió */
    /* Estos NO restan */
    R_VARIOS,       /* soltó varios archivos */
    R_CARPETA,      /* soltó una carpeta */
    R_RUTA_TEXTO,   /* pegó una ruta como texto */
    R_VACIO,        /* no había nada útil que revisar */
    R_ILEGIBLE      /* no se pudo abrir el archivo */
} Resultado;

#define RESTA_PUNTO(r) ((r) >= R_INCORRECTO && (r) <= R_CONTENIDO)

/* Un reto = un intento de nivel con su llave y sus archivos */
typedef struct {
    int   nivel;                          /* 1..10 */
    WCHAR llave[LLAVE_LEN + 1];
    WCHAR ruta[RUTA];                     /* ruta exacta del archivo real */
    WCHAR carpeta[RUTA];                  /* carpeta que lo contiene */
    WCHAR nombreArchivo[MAX_PATH];
    WCHAR pista[TEXTO_PISTA];             /* texto grande; *asteriscos* = resaltado */
    WCHAR pistaExtra[TEXTO_PISTA];        /* lo que revela el botón Pista */
    WCHAR rutaCopiable[RUTA];             /* nivel 5: lo que copia el botón "Copiar ruta" */
    int   nSenuelos;
    WCHAR senuelos[MAX_SENUELOS][LLAVE_LEN + 1];  /* llaves falsas */
    WCHAR rutaTrampa[RUTA];               /* nivel 9: llave.txt.jpg */
    BOOL  enPapelera;                     /* nivel 10 */
} Reto;

/* Estado del juego */
typedef struct {
    HINSTANCE   hInst;
    HWND        hwnd;
    Pantalla    pantalla;
    WCHAR       nombre[64];
    int         nivel;                    /* 1..10 */
    int         calificacion;             /* 0..10 */
    int         errores[NUM_NIVELES];
    int         rendiciones[NUM_NIVELES];
    BOOL        pistaUsada;
    BOOL        pistaVisible;
    BOOL        nivelSuperado;
    BOOL        nivelFallido;             /* no se pudo preparar el nivel */
    Reto        reto;
    TipoMensaje tipoMsg;
    WCHAR       mensaje[600];
    SYSTEMTIME  fechaFinal;
    WCHAR       codigo[8];
} Juego;

/* Colores semánticos (claro: fondo amarillo y texto negro; oscuro: al revés) */
typedef struct {
    COLORREF texto, fondo, acento, deshab;
    BOOL     oscuro;
} Tema;

/* Controles y recursos gráficos */
typedef struct {
    UINT   dpi;
    float  escala;
    int    ancho, alto;                   /* tamaño del área cliente en píxeles */
    BOOL   sofia;                         /* TRUE si cargaron las Sofia Sans empotradas */
    Tema   t;
    HFONT  fTitulo, fKicker, fSubHeader, fH1, fH2, fH3;
    HFONT  fPista, fPistaB, fPistaChica, fPistaChicaB;
    HFONT  fTexto, fTextoB, fChico, fChicoB, fBoton, fEdit, fCodigo, fNota, fNotaHeader;
    HFONT  fDlg, fDlgB;                   /* modo maestro */
    HWND   hEditNombre, hBtnEmpezar;
    HWND   hEditLlave, hBtnComprobar, hBtnPista, hBtnRendirse, hBtnSiguiente, hBtnCopiar;
    HWND   hBtnSalir;
    HWND   hover;                         /* botón bajo el ratón */
    HBRUSH brFondo;
    HICON  icono, iconoChico;
} Ui;

/* Identificadores de controles */
enum {
    IDC_NOMBRE = 1001, IDC_EMPEZAR, IDC_LLAVE, IDC_COMPROBAR, IDC_PISTA,
    IDC_RENDIRSE, IDC_SIGUIENTE, IDC_COPIAR, IDC_SALIR
};

extern Juego g;
extern Ui    ui;

/* ---------- util.c ---------- */
void  Azar_Bytes(void *buf, ULONG n);
UINT  Azar(UINT n);                                   /* 0..n-1 */
int   AzarRango(int a, int b);                        /* a..b */
void  Barajar(int *v, int n);
BOOL  Md5TextoHex(const WCHAR *texto, WCHAR hex[33]);
void  GenerarLlave(WCHAR llave[LLAVE_LEN + 1]);
void  Cad_Copiar(WCHAR *dst, size_t cap, const WCHAR *src);
void  Cad_Recortar(WCHAR *s);
BOOL  Cad_IgualSinMayus(const WCHAR *a, const WCHAR *b);
void  NormalizarNombre(const WCHAR *in, WCHAR *out, size_t cap);
void  CodigoVerificacion(const WCHAR *nombre, int calif, const SYSTEMTIME *f, WCHAR out[8]);
BOOL  LeerTextoArchivo(const WCHAR *ruta, WCHAR *out, int cap);
void  ExtraerLlave(const WCHAR *texto, WCHAR *out, size_t cap);
BOOL  PareceRuta(const WCHAR *texto);
BOOL  RutasIguales(const WCHAR *a, const WCHAR *b);
BOOL  CopiarTextoPortapapeles(HWND hwnd, const WCHAR *texto);

BOOL  Manifiesto_Init(void);
BOOL  Manifiesto_Agregar(WCHAR tipo, const WCHAR *ruta); /* 'A' archivo, 'C' carpeta, 'P' archivo de papelera */
BOOL  Manifiesto_Contiene(const WCHAR *ruta);
int   Limpieza_Ejecutar(void);                         /* devuelve cuántas entradas quedaron pendientes */
const WCHAR *Manifiesto_Ruta(void);

/* ---------- niveles.c ---------- */
BOOL  Niveles_Init(void);
BOOL  Nivel_Generar(int nivel, Reto *r);
const WCHAR *Nivel_Titulo(int nivel);
Resultado Nivel_ValidarArchivo(const Reto *r, const WCHAR *ruta);
Resultado Nivel_ValidarTexto(const Reto *r, const WCHAR *texto);

/* ---------- ui.c ---------- */
void  Ui_CargarFuentesEmpotradas(HINSTANCE hInst);
BOOL  Ui_LeerTema(void);                               /* TRUE si cambió */
void  Ui_AplicarTema(HWND hwnd);
void  Ui_PrepararBoton(HWND boton, BOOL invertido);   /* botón owner-draw con estilo RainBW */
void  Ui_CrearControles(HWND hwnd);
void  Ui_AjustarDpi(HWND hwnd, UINT dpi, const RECT *sugerido);
void  Ui_Distribuir(void);
void  Ui_Pintar(HWND hwnd, HDC hdc);
void  Ui_DibujarBoton(const DRAWITEMSTRUCT *di);
HBRUSH Ui_ColorEdit(HDC hdc);
void  Ui_Liberar(void);
int   S(int v);                                        /* escala unidades lógicas a píxeles */

/* ---------- main.c ---------- */
void  Juego_ProcesarResultado(Resultado r);

#endif
