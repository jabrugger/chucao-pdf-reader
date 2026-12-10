# Revisión de las ramas de Neumotron — 2026-12-10

Se revisaron los commits `c2a2d78` y `88282cc` sin incorporarlos ni modificar
las ramas remotas. Ambos diagnósticos son incorrectos.

## Render progresivo

`FPDF_RenderPageBitmap_Start` se continúa con `FPDF_RenderPage_Continue`
y se libera con `FPDF_RenderPage_Close`. Es la API que declara el SDK usado
por Chucao en `deps/pdfium/include/fpdf_progressive.h` (líneas 127–149),
y coincide con la [cabecera oficial de PDFium](https://pdfium.googlesource.com/pdfium/+/refs/heads/main/public/fpdf_progressive.h).

Las funciones `FPDF_RenderPageBitmap_Continue` y `FPDF_RenderPageBitmap_Close`
propuestas en `c2a2d78` no están declaradas. Aplicar esa rama rompería la
compilación de ambos caminos de renderizado. Se conserva el código actual.

## Temporizador de selección

Según la [documentación de SetTimer de Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-settimer),
una llamada con la misma ventana e identificador reemplaza y reinicia el
temporizador existente. `SetTimer(window, 4, 35, nullptr)` no acumula temporizadores.
`EndSelection` ya usa `KillTimer(window, 4)` al terminar la selección.

El `KillTimer` agregado en `88282cc` es redundante; no corrige la fuga que
describe el informe. Se conserva el código actual.

## Alcance de accesibilidad

El informe también incluye cambios locales todavía en revisión como si fueran
validaciones completas. Los roles y estados nativos de las opciones se están
corrigiendo; eso no equivale a ofrecer lectura accesible del contenido del PDF,
ni demuestra que Narrador/NVDA anuncien correctamente toda la aplicación.

## Validación local

La compilación Release completa, CTest (`console-suite`) y
`scripts/test-reader.ps1 -Executable 'cmake-audit/Release/Chucao.exe'` terminaron
correctamente el 2026-12-10. La prueba aislada de temas/accesibilidad también
terminó con `success:true`. Las ramas propuestas permanecen sin incorporar.
