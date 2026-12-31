# Avisos de terceros

Chucao PDF Reader incluye el motor PDFium y sus dependencias. El código propio
de Chucao se distribuye con la licencia MIT incluida en [LICENSE](LICENSE).

## PDFium

- Licencia: BSD de tres cláusulas (estilo BSD).
- Origen del binario: distribución comunitaria
  [`bblanchon/pdfium-binaries`](https://github.com/bblanchon/pdfium-binaries),
  versión `chromium/8193`, Windows x64, compilada sin V8.
- Uso: `pdfium.dll` se carga dinámicamente al abrir el primer documento.
- Texto completo: `licenses/pdfium.txt` dentro del paquete y
  `deps/pdfium/LICENSE` en el repositorio de trabajo.

El archivo `pdfium.dll` no se versiona en Git. La versión fijada, su URL y su
SHA-256 están en `scripts/dependencies.json`; el proceso de actualización está en
[pdfium-update.md](docs/pdfium-update.md).

## Dependencias de PDFium

La distribución de PDFium incluye, entre otras, las siguientes bibliotecas. Cada
texto de licencia se copia al paquete dentro de `licenses/`.

| Biblioteca | Archivo de licencia |
| --- | --- |
| Abseil | `abseil.txt` |
| AGG (agg23) | `agg23.txt` |
| Dragonbox | `dragonbox-Apache2-LLVM.txt`, `dragonbox-Boost.txt` |
| fast_float | `fast_float.txt` |
| FreeType | `freetype.txt` |
| HarfBuzz | `harfbuzz.txt` |
| Highway | `highway.txt` |
| ICU | `icu.txt` |
| Little CMS | `lcms.txt` |
| libjpeg-turbo | `libjpeg_turbo.ijg`, `libjpeg_turbo.md` |
| OpenJPEG | `libopenjpeg.txt` |
| libpng | `libpng.txt` |
| llvm-libc | `llvm-libc.txt` |
| simdutf | `simdutf.txt` |
| zlib | `zlib.txt` |

Los avisos se obtienen del propio paquete de PDFium descargado, de modo que una
actualización del motor actualiza también esta lista. Revisar el contenido de
`deps/pdfium/licenses` al cambiar de versión y ajustar la tabla si aparecen o
desaparecen dependencias.

## QPDF — inspección de destinos

- Versión: 12.4.4, distribución oficial `qpdf-12.4.4-msvc64.zip` de
  [qpdf/qpdf](https://github.com/qpdf/qpdf/releases/tag/v12.4.4).
- Licencia: Apache 2.0; texto completo y avisos originales en
  `licenses/qpdf/LICENSE.txt` y `licenses/qpdf/NOTICE.md`.
- Uso: se carga en el proceso auxiliar, solo al navegar a un destino cuyo
  parámetro cero puede representar `null`. No sustituye el renderizado de PDFium.
- La distribución incluye bibliotecas de ejecución de Microsoft app-local en
  `qpdf/`, sin modificaciones, procedentes del mismo paquete oficial. No hace
  falta instalar un redistribuible en el sistema.
- QPDF enlaza sus dependencias zlib, libjpeg-turbo y OpenSSL estáticamente.
  Los avisos zlib y libjpeg-turbo están en `licenses/zlib.txt`,
  `licenses/libjpeg_turbo.md` y `licenses/libjpeg_turbo.ijg`. OpenSSL 3 se
  distribuye bajo Apache 2.0; véase `licenses/qpdf/LICENSE.txt` y
  [la información oficial de licencias](https://openssl-library.org/source/license/).

URL y SHA-256 del binario están fijados en `scripts/dependencies.json`.
El código fuente oficial de esta versión está disponible en
[qpdf-12.4.4.tar.gz](https://github.com/qpdf/qpdf/releases/download/v12.4.4/qpdf-12.4.4.tar.gz)
(SHA-256 `a01a144904e591f075ffb9e9e559efb52996279badd88ac46d662d3bbc5e36ef`).
Los textos de licencia y avisos incluidos son los de la etiqueta `v12.4.4` del
repositorio oficial, sin modificaciones.

## Marcas y arte

El icono y la imagen de bienvenida fueron aportados por el usuario del proyecto.
Microsoft Windows, Visual Studio y las bibliotecas mencionadas pertenecen a sus
respectivos titulares. Chucao no está afiliado a Google, PDFium ni a los autores
de esas bibliotecas.
