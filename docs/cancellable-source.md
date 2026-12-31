# Destinos null y lecturas cancelables — 2026-12-10

## Lecturas

PDFium sigue viviendo en un único hilo gestionado. `FPDF_LoadCustomDocument`
obtiene bloques mediante una tubería local con E/S superpuesta. El auxiliar
`Chucao.FileReader.exe` abre el archivo y hace las lecturas potencialmente lentas.
No tiene interfaz, no inicia PDFium y nunca escribe el PDF.

Durante la espera se consulta la cancelación cada 20 ms. Cambiar de documento,
cerrar, sustituir un render/destino o cancelar una búsqueda/miniatura interrumpe la espera.
Se cancela la operación local de la tubería y se termina el auxiliar de solo
lectura mediante un Job Object. Su cierre mata también al auxiliar si termina
el proceso principal. No se termina ningún hilo del lector ni se abandona una
operación del sistema sobre un búfer perteneciente a PDFium.

Después de cancelar una lectura se descarta el documento interno de PDFium antes
de la operación siguiente: un fallo de callback puede contaminar sus cachés.
Al retomar el mismo archivo se conserva la rotación de lectura. La contraseña
necesaria para reabrirlo permanece únicamente en RAM mientras está abierto y se
borra al cerrar/cambiar el documento; nunca se pasa en argumentos del proceso ni
se escribe en disco. El transporte y el auxiliar permanecen aislados por documento.

Se solicitan bloques exactos, sin descargar todo el archivo ni hacer precarga
remota adicional. Las lecturas realizadas durante la apertura se pueden conservar
en una caché de hasta 2 MiB, 2048 entradas y 64 KiB por entrada.

## Coordenadas null

PDFium devuelve cero tanto para `null` como para cero en FitH/FitV/FitBH/FitBV.
QPDF se carga dinámicamente **en el auxiliar y solo al navegar a un destino
ambiguo**. Su ABI C permite consultar el arreglo original, incluso dentro de
objetos comprimidos o documentos cifrados. El renderizado sigue usando PDFium.

Se resuelven marcadores por su ruta jerárquica y enlaces por índice de anotación.
Las coordenadas omitidas/null se conservan como valores PDF y se transforman sobre
la página de destino; un cero explícito sigue siendo cero. Un error de inspección
no produce un salto basado en una coordenada adivinada. Los handles temporales de
QPDF se liberan entre consultas.

## Pruebas ejecutadas

- `source-test`: cero/null en XYZ, FitH, FitV, FitBH y FitBV; índice anidado,
  enlaces, destinos directos/con nombre, objetos comprimidos, AES-256 y rutas Unicode.
- Cambio entre páginas con rotaciones intrínsecas distintas: conserva el valor
  PDF anterior en el eje visual correspondiente.
- Apertura y lectura deliberadamente bloqueadas durante 30 segundos en el
  auxiliar de prueba: otro PDF abre y renderiza en menos de dos segundos.
- Recurso de página bloqueado: sustituir el render recupera el parser y entrega
  el bitmap vigente del mismo documento en menos de dos segundos.
- Cerrar con una apertura bloqueada termina el worker en menos de un segundo.
- Inspección de un destino bloqueada: un segundo salto cancela el primero y
  entrega únicamente el destino vigente en menos de dos segundos.
- Fixture disperso mayor de 4 GiB: abre por la vía nativa y resuelve null en el índice.
- Compilación Release, CTest y suite completa de `test-reader.ps1`: correctos.

El bloqueo se inyecta únicamente en el ejecutable de prueba; el auxiliar distribuido
no tiene opciones de simulación. Esto verifica el transporte y su cancelación, no
pretende ser una medición de un proveedor remoto real.

## Rendimiento y límite conocido

Siete aperturas alternadas por ejecutable, con `sample.pdf` sintético ya en caché,
compilaciones nativas `/MT`: mediana de primera composición 203,39 ms antes y
205,31 ms después; apertura del documento 77,47 y 86,58 ms. Son mediciones locales
con variación entre ejecuciones, no una comparación de red ni de caché fría.
El auxiliar mínimo evita cargar las dependencias gráficas de la aplicación.
QPDF no interviene en la primera página.

El descriptor público `FPDF_FILEACCESS` usa `unsigned long`, de 32 bits en Windows.
Para archivos mayores de 4 GiB, el auxiliar `Chucao.FileReader.exe` carga
`pdfium.dll` bajo demanda (`/DELAYLOAD:pdfium.dll`, sin coste para PDF menores
de 4 GiB) y ejecuta `FPDF_LoadDocument` y las operaciones del motor dentro del
propio proceso aislado (`src/pdf-large-engine.h`). Así se mantienen accesos de
64 bits sin cargar el archivo completo en RAM y la misma cancelación por tubería
y Job Object al cambiar de documento, cerrar o sustituir un render, conservando
la rotación tras la recuperación.

QPDF y sus bibliotecas se descargan con SHA-256 fijado en `scripts/dependencies.json`. El
paquete incluye el auxiliar, las DLL bajo `qpdf/` y los avisos de licencia.
