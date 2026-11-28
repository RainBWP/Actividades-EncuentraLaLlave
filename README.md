# Busca la Llave

App de Windows para practicar la búsqueda de archivos con el Explorador. En cada uno de los 10 niveles la app esconde un `.txt` con una llave; el alumno lo encuentra y lo entrega arrastrándolo, pegándolo con Ctrl+V o escribiendo la llave.

## Descargar

La versión lista para usar está en **Releases** (`BuscaLaLlave.exe`). GitHub la compila sola con cada push a `main` ([.github/workflows/release.yml](.github/workflows/release.yml)) y la publica como **v1.0**. También se puede lanzar a mano desde la pestaña **Actions** → "compilar y publicar" → **Run workflow**.

## Compilar

1. Instala gcc (MinGW-w64):
   - **MSYS2**: instala desde https://www.msys2.org, abre "MSYS2 UCRT64" y ejecuta `pacman -S mingw-w64-ucrt-x86_64-gcc`. Luego agrega `C:\msys64\ucrt64\bin` al `PATH`.
   - **WinLibs**: descarga desde https://winlibs.com, descomprime y agrega su carpeta `bin` al `PATH`.
2. Ejecuta `build.bat`. Genera `BuscaLaLlave.exe`, un solo archivo estático que no necesita instalarse.

Las fuentes Sofia Sans ya vienen convertidas en `fonts/*.ttf` y se empotran en el `.exe`. Si no están, la app usa Segoe UI. Para regenerarlas desde los `.woff2`:

```
pip install fonttools brotli ttfautohint-py
python fonts/convertir.py
```

## Usar

1. El alumno abre `BuscaLaLlave.exe`, escribe su nombre y presiona **empezar**.
2. En cada nivel lee la pista, busca el archivo en el Explorador y lo entrega de una de estas formas:
   - lo arrastra a la ventana;
   - lo copia en el Explorador y presiona Ctrl+V en la app;
   - copia el texto de la llave y presiona Ctrl+V;
   - escribe la llave y presiona **comprobar**.
3. Se empieza con 10 puntos y cada intento incorrecto resta 1. Después de 3 errores en un nivel se activan **pista**, que muestra la carpeta exacta y no resta, y **rendirse**, que resta 1 y esconde una llave nueva.
4. La pantalla final muestra la calificación, los errores por nivel, la fecha y un **código de verificación** de 6 caracteres.

## Modo maestro

En la ventana de la app presiona **Ctrl+Shift+M**. Escribe el nombre, la calificación, la fecha y el código que aparecen en la pantalla final del alumno, y presiona **verificar**.

- El nombre no distingue mayúsculas, acentos ni espacios extra: "José Pérez" y "jose perez" dan el mismo código.
- La fecha tiene que ser la que muestra la pantalla final.
- La ventana solo dice si el código es válido; nunca muestra el código correcto.

## Limpieza

- La app anota todo lo que crea en `%LOCALAPPDATA%\BuscaLlave\manifest.txt`.
- Borra solo eso: al superar un nivel, al rendirse, al salir y al volver a abrirse si se cerró de golpe.
- Nunca sobrescribe nada; si un nombre ya existe, elige otro.
- Antes de borrar un archivo comprueba que lo creó la app.
- Si un archivo del nivel 10 sigue en la Papelera, lo deja ahí.

## Notas para el salón

- Las carpetas se toman con `SHGetKnownFolderPath`, así que funcionan aunque Documentos esté en OneDrive. Las pistas usan el nombre que muestra el Explorador: "Documentos" en Windows en español.
- Si Windows Defender tiene activado el **acceso controlado a carpetas**, puede bloquear Documentos, Imágenes o Escritorio. En ese caso la app usa las carpetas que sí puede escribir; también puedes permitir `BuscaLaLlave.exe` en Defender.
- Si la Papelera no está disponible (por ejemplo, en una unidad de red), el nivel 10 se cambia por un reto de búsqueda.
- El diseño sigue `claude.md` (RainBW) y respeta el modo claro u oscuro de Windows.
