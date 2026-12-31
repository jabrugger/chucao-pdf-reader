# Distribución portable

Chucao se distribuye como una carpeta portable con el ejecutable, el motor
PDFium y los avisos legales. No requiere instalador, no escribe claves de
registro, no asocia archivos y no instala servicios.

## Generar el paquete

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package.ps1
```

El script compila con `scripts/build.cmd` (CMake), toma la versión de `src/app-info.h` y
crea:

```text
dist/
  Chucao-0.2.29-win-x64/
    Chucao.exe
    pdfium.dll
    LEEME.txt
    LICENSE
    THIRD-PARTY-NOTICES.md
    licenses/…
  Chucao-0.2.29-win-x64.zip
  Chucao-0.2.29-symbols.zip
```

`symbols.zip` contiene `Chucao.pdb` y `Chucao.FileReader.pdb`, que permiten leer un
volcado de error de esa versión exacta. `scripts/test-package.ps1` comprueba que
correspondan a los ejecutables del ZIP.

`Chucao.exe` lleva el manifiesto de Windows incrustado (Common Controls v6 y
`asInvoker`), así que no necesita ningún `Chucao.exe.manifest` externo. El
paquete y el instalador no lo copian; ver [instalador](installer.md).

La carpeta `dist/` está excluida de Git. Para preparar una nueva release usar:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/prepare-release.ps1 -Version X.Y.Z
```

Esto actualiza `CHUCAO_VERSION_STRING`, `CHUCAO_VERSION_NUMBERS` y
`CHUCAO_RELEASE_DATE` (con la fecha actual en `America/Buenos_Aires`), además de
`CMakeLists.txt` y la documentación. Al empaquetar una versión nueva aún sin tag
Git, `scripts/package.ps1` comprueba que `CHUCAO_RELEASE_DATE` coincida con el día
actual en `America/Buenos_Aires` para evitar reutilizar la fecha anterior; al
recompilar una versión ya etiquetada, conserva su fecha de publicación original.
La fecha se incluye en «Acerca de», en el bloque `VERSIONINFO` (`ReleaseDate`) y
en `LEEME.txt`.

Para reempaquetar una compilación existente sin recompilar:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package.ps1 -SkipBuild
```

## Verificar el paquete

```powershell
powershell -ExecutionPolicy Bypass -File scripts/test-package.ps1
```

El script descomprime el paquete más reciente en `test-results/package-check`,
comprueba la presencia de los archivos obligatorios y ejecuta el lector
empaquetado con la prueba oculta de apertura y renderizado. Genera
`sample.pdf` si todavía no existe.

La verificación automática no reemplaza estas pruebas manuales antes de
publicar:

- Ejecutar desde una carpeta con espacios y caracteres Unicode en la ruta.
- Comprobar que `Chucao.exe` abre sin `pdfium.dll` (debe fallar de forma
  controlada) y que funciona con el DLL junto a él.
- Probar un PDF normal, uno protegido y uno con índice y enlaces.
- Revisar la ventana a 100 %, 150 % y 200 % de escala.
- Confirmar que no se crean asociaciones ni se escribe en el registro.
- Revisar los avisos y licencias incluidos.

## Requisitos y límites

- Windows 10 u 11 x64. La compilación es Release x64 con el runtime estático de
  MSVC; no requiere redistribuibles de Visual C++.
- No hay telemetría ni conexión de red propia. Un clic explícito en un enlace
  HTTP/HTTPS abre el navegador predeterminado.
- El ejecutable no está firmado. Windows SmartScreen puede mostrar una
  advertencia al abrirlo en otra PC; firmar el binario queda pendiente.
- Datos locales: `%LOCALAPPDATA%\ChucaoPDFReader\reading-state.dat` guarda rutas
  recientes y posiciones, y `last-session.dat` la última sesión si se activó esa
  opción (no contraseñas ni contenido). Se pueden borrar desde **Inicio → Borrar historial** o eliminando los archivos con el
  lector cerrado.
- Espacio en disco del paquete descomprimido: alrededor de 11 MiB.

## Licencia y terceros

El código propio usa la licencia MIT de [LICENSE](../LICENSE). El motor PDFium
y sus dependencias conservan sus licencias; ver
[THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md). El paquete copia los textos
desde `deps/pdfium/licenses`, por lo que hay que regenerarlo después de
actualizar el motor (ver [pdfium-update.md](pdfium-update.md)).

## Instalador y publicación en GitHub

`scripts/package-installer.ps1` genera el instalador con Inno Setup 7 a partir
del paquete portable y crea `dist/SHA256SUMS.txt` con los hashes SHA-256 del
ZIP portable, los símbolos y el instalador. Instala por
usuario, ofrece la asociación opcional de PDF y un acceso directo opcional, y
desinstala archivos, accesos y sus entradas de asociación. El instalador no está
firmado. Ver [installer.md](installer.md) para el detalle y las pruebas manuales
pendientes.

La publicación la hace GitHub Actions al subir una etiqueta: ver
[releasing.md](releasing.md).

El actualizador automático de Chucao valida el instalador descargado contra
`SHA256SUMS.txt` antes de ejecutarlo (ver [updater.md](updater.md)). Si una
release no incluye `SHA256SUMS.txt`, el lector no descarga el instalador y cae
al aviso clásico para abrir la página de descargas en el navegador.
