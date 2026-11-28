# Diseño RainBW (rainbwp.com)

Sigue este diseño en todo lo que construyas. Es plano, con mucho contraste y gritón: solo 4 colores, tipografía muy pesada, esquinas rectas y nada de sombras. No inventes colores, fuentes, radios ni efectos que no estén aquí.

## Tokens

Úsalos siempre como variables CSS; no escribas los hex sueltos en componentes.

```css
:root {
  color-scheme: light dark;

  /* Paleta: solo estos 4 colores */
  --black: #000000;
  --yellow: #ffe100;
  --white: #ffffff;
  --grey: #747474;

  /* Semánticos (light / dark) */
  --text-color: light-dark(var(--black), var(--yellow));
  --background-color: light-dark(var(--yellow), var(--black));
  --accent-color: var(--white);   /* borde de botones */
  --disable-color: var(--grey);   /* deshabilitado */

  --font-heading: "Sofia Sans", sans-serif;
  --font-text: "Sofia Sans Condensed", sans-serif;

  --content-max: 700px;
  --gutter: 10px;
}
```

- El tema sigue a `prefers-color-scheme`: light es fondo amarillo con texto negro; dark, al revés.
- **Inversión:** el header (hero) y el footer usan `background: var(--text-color)` y `color: var(--background-color)`. Todo lo demás va al derecho.
- Nada de degradados, transparencias, sombras ni colores fuera de la paleta.

## Tipografía

Las dos familias son variables (pesos 1–1000) y se usan con `font-optical-sizing: auto`.

| Uso | Familia | Tamaño / peso |
| --- | --- | --- |
| Título del header | Sofia Sans | 128px / 1000, line-height 0.8, MAYÚSCULAS |
| Kicker del header | Sofia Sans | 32px / 400 |
| Subtítulo del header | Sofia Sans Condensed | 32px / 400 |
| h1 | Sofia Sans | 40px / 900 |
| h2 (título de sección) | Sofia Sans | 32px / 900 |
| h3 (tarjeta, grupo) | Sofia Sans | 28px / 900 |
| h4 | Sofia Sans | 24px / 900 |
| p, a | Sofia Sans Condensed | 20px / 400 |
| Botón | Sofia Sans Condensed | 16px / 700 |
| Título del footer | Sofia Sans Condensed | 20px / 700 |
| Copyright | Sofia Sans Condensed | 12px / 400 |
| body base | Sofia Sans Condensed | 14px / 400, line-height normal |

- `h1`–`h4` y `p` van con `margin: 0`.
- **Solo el header lleva kicker + título + subtítulo.** Los demás headings van solos, nunca con subtítulo.
- El texto va en minúsculas (títulos de sección, párrafos, kickers, botones). Solo el título del header va en MAYÚSCULAS.
- Si el título del header no cabe a 128px, se reduce con `clamp()`, p. ej. `clamp(72px, 21vw, 88px)`.

## Layout

- Cada bloque es un `<section>` hijo directo de `<body>`, a todo el ancho, con su propio `background: var(--background-color)`.
- El contenido vive en una columna centrada de 700px:
  `padding-inline: max(var(--gutter), calc((100% - var(--content-max)) / 2));`
- Secciones y footer: `padding-block: 10px`, flex en columna, `align-items: flex-start` y `gap: 10px`.
- Tarjetas y grupos de habilidades se alinean a la **derecha**; secciones y header, a la izquierda.
- Tamaños de referencia: teléfono 393px y escritorio 1440px.

## Forma

- `border-radius: 0` en todo.
- **Sin sombras, nunca.**
- Bordes gruesos: 5px en botones.
- Focus: `outline: 2px solid currentColor; outline-offset: 2px`. En el botón, el outline va en `--accent-color`.
- Las imágenes de proyecto siempre van en 16:9 (`object-fit: cover`).
- Respeta `prefers-reduced-motion`: sin `scroll-behavior: smooth` cuando el usuario lo pide.

## Componentes

### Botón

Es el único estilo de botón.

```css
.boton {
  display: inline-flex; justify-content: center; align-items: center; gap: 10px;
  padding: 10px 30px;
  border: 5px solid var(--accent-color); border-radius: 0;
  background: var(--background-color); color: var(--text-color);
  font-family: var(--font-text); font-size: 16px; font-weight: 700;
  line-height: normal; text-decoration: none; white-space: nowrap; cursor: pointer;
}
.boton:hover { border-color: var(--text-color); }
.boton:disabled { border-color: var(--disable-color); color: var(--disable-color); cursor: not-allowed; }
```

- Texto en minúsculas ("github", "download").
- Icono opcional de 20×20 que toma el color del texto. Se aplica como máscara CSS: `background: currentColor` + `mask: url(icono.svg)`.
- Un botón de solo icono lleva `aria-label`.
- Dentro del header, el botón conserva los colores de la página (no se invierte).

### Header (hero)

Va arriba de todas las páginas, con los colores invertidos.

- Contenedor: `min-height: 80svh`, `padding-top: 100px`, `padding-bottom: 20px`, gap de 19px, gutter de 20px y `overflow: clip`. En teléfono el contenido va abajo (`justify-content: flex-end`); desde 1000px de ancho, centrado.
- Orden de arriba a abajo:
  1. **Botón Inicio** (solo en páginas secundarias): un botón de solo icono de casa, con `aria-label="Inicio"`.
  2. **Figura del dimi**: 178px de alto. El dimi es la silueta-mascota, proporción 279:219. Crece de 279px de ancho (pantalla de 393px) a 586px (pantalla de 1440px) y se sale por la derecha. Su relleno es el color de texto del header y su trazo de 6px es el fondo del header.
  3. **Bloque de texto** de 353px como máximo: kicker, título y subtítulo.
  4. **Botones** opcionales, con gap de 20px. Inicio pone github y linkedin; las páginas secundarias pueden no llevar ninguno.
  5. **Flecha** chevron-down centrada, de 20px de alto, que baja a la primera sección.

### Sección

- Un `h2` en minúsculas, sin subtítulo, y luego el contenido.
- Los párrafos de presentación ("algo de mi...") van con `text-align: justify` y `gap: 0`.

### Tarjeta grande (proyecto)

- `article` en columna, a todo el ancho, con `text-align: right`.
- Orden: imagen 16:9 → `h3` → fila de botones (alineada a la derecha, gap de 20px, `padding-block: 10px`) → párrafo con `text-align: justify; text-align-last: right`.

### Programas (habilidades)

- Arriba, el contenido de imágenes: logos de 40×40 en una fila con `flex-wrap`, alineada a la derecha, con gap de 10px.
- Debajo, el título de la imagen: un `h3` alineado a la derecha.

### Footer

- Colores invertidos, `padding-bottom: 100px`.
- Orden:
  - "rain" (20px/700)
  - una línea de texto
  - lista de enlaces con viñetas (`padding-left: 21px`)
  - copyright a 12px con `margin-top: 20px`

## Iconos

- Los iconos de UI son de coolicons: trazo de 2px, remates y uniones redondeados, siempre en `currentColor`.
- Nunca uses emoji como icono.
- Los logos de herramientas van a color y a 40×40; son contenido, no iconos de UI.

---

## Proyecto: Busca la Llave (app de escritorio Win32)

Este repo es una app en C + Win32 pintada a mano con GDI. Aplica el diseño de arriba, traducido de CSS a GDI. Este diseño manda sobre cualquier otro estilo (blanco, `#FFC800`, `#1A1A1A`, Saira…).

### Tokens en C (`app.h`, `ui.c`)

| Token | Macro | Valor |
| --- | --- | --- |
| `--black` | `RB_NEGRO` | `RGB(0x00,0x00,0x00)` |
| `--yellow` | `RB_AMARILLO` | `RGB(0xFF,0xE1,0x00)` |
| `--white` | `RB_BLANCO` | `RGB(0xFF,0xFF,0xFF)` |
| `--grey` | `RB_GRIS` | `RGB(0x74,0x74,0x74)` |

- Los semánticos viven en `ui.t` (`Tema`): `texto`, `fondo`, `acento` (blanco, borde de botones) y `deshab` (gris). Nunca uses un `RGB()` suelto en el dibujo.
- El tema sigue a Windows (`AppsUseLightTheme` en `HKCU\...\Themes\Personalize`); se actualiza en vivo con `WM_SETTINGCHANGE "ImmersiveColorSet"`. La barra de título oscura va con `DwmSetWindowAttribute(20)`, cargado en tiempo de ejecución.
- Para probar un tema sin tocar Windows: compila con `-DFORZAR_CLARO` o `-DFORZAR_OSCURO`.
- Gris **solo** para deshabilitado o pendiente (niveles que aún no llegan). Nunca para texto secundario: la jerarquía se hace con peso y tamaño.
- El éxito **no** es verde: es un bloque invertido (fondo `texto`, letra `fondo`).

### Tipografía

GDI no lee WOFF2 ni elige pesos de una fuente variable cargada en memoria. Por eso `fonts/convertir.py` genera TTF estáticos (con ttfautohint) a partir de los `.woff2`, y `build.bat` los empotra como recursos `FUENTE`.

| Familia GDI | Peso | Uso |
| --- | --- | --- |
| Sofia Sans ExtraBlack | 1000 | título del header, calificación final, código de verificación |
| Sofia Sans Black | 900 | h1–h3 |
| Sofia Sans | 400 | kicker del header |
| Sofia Sans Condensed | 400 / 700 | texto, campos, botones y chips |

- Respaldo, si no cargan: Segoe UI Black para los títulos y Segoe UI para lo demás.
- Se dibuja con `ANTIALIASED_QUALITY` (escala de grises): ClearType mete franjas de color que no están en la paleta.
- Tamaños para la ventana de 900×640 (px lógicos a 96 DPI, que luego se escalan por DPI). Son más grandes que en web porque la usan niños:

| Uso | Tamaño / peso |
| --- | --- |
| Título del header | 58 / 1000, MAYÚSCULAS |
| Kicker | 20 / 400 |
| Subtítulo del header | 21 / 400 |
| h1 | 34 / 900 |
| h2 | 26 / 900 |
| h3 | 21 / 900 |
| Pista | 28 (baja a 22 o 20 si no cabe) |
| Párrafo | 20 |
| Nota | 17 |
| Botón | 21 / 700 |
| Campo de texto | 26 |

### Minúsculas

Todo el texto que escribe la app va en minúsculas: botones, títulos, mensajes, pistas, diálogos y cuadros de confirmación. Conservan su forma exacta:
- el título del header (`BUSCA LA LLAVE`), en mayúsculas;
- el contenido de los `.txt`, `Encontraste la llave! Copiala: XXXXXXXX` (lo pide la especificación y la limpieza lo usa como marca);
- los nombres de archivo, las rutas y los nombres de carpeta tal como los muestra el Explorador;
- el nombre del alumno y la llave (hex en mayúsculas);
- el título de la ventana, `Busca la Llave`.

### Componentes

- **Header:** una banda invertida de 124 px con kicker, título y subtítulo. A la derecha va la calificación (kicker + número 62/1000) o, en el inicio, el icono de llave.
- **Botón** (owner-draw, `Ui_DibujarBoton`):
  - borde de 5 px en `acento`, fondo `fondo` y texto `texto`;
  - hover: borde en `texto`; deshabilitado: borde y texto grises con cursor de prohibido;
  - foco: contorno de 2 px en `acento`, separado 2 px. Para que quepa, la ventana del botón es 4 px más grande por lado.
  - Dentro de un bloque invertido conserva los colores de la página.
- **Campo de texto:** borde de 5 px en `acento` sobre `fondo`; con foco, contorno de 2 px en `texto` separado 2 px.
- **Resaltado** (`*texto*` en las pistas): un chip invertido que se parte por línea si el texto no cabe.
- **Zona para soltar:** borde punteado de 5 px en `texto`, con rayas rectas.
- **Progreso de niveles:** hecho = relleno `texto`; actual = borde de 5 px en `texto`; pendiente = borde de 3 px gris.
- **Mensajes:** "casi" va en una caja con borde de 5 px en `acento`; la información va como texto suelto; el acierto, en bloque invertido.
- **Iconos** (llave, archivo, palomita): de trazo, con remates y uniones redondeados, en `texto`.
- **Modo maestro:** usa los mismos colores, fuentes y botones; el selector de fecha se queda con el estilo del sistema.
- **Ícono de la app:** un cuadrado recto `#ffe100` con la llave en negro.

### No aplica aquí

No se usan: el dimi, el footer, las tarjetas de proyecto, los botones de github/linkedin, las imágenes 16:9, el hero de 80svh ni el layout CSS de secciones a 700 px.