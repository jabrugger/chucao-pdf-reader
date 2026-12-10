# Navegación desde el índice — actualizado 2026-12-10

Un clic o Enter en una entrada del índice lleva a su destino dentro del PDF.
Los destinos XYZ respetan sus coordenadas, incluidas rotación y CropBox. El índice
conserva el zoom y el modo de ajuste elegidos por el usuario; los enlaces internos
sí aplican el zoom positivo del destino, conservándolo con cero o null.
Alt+Izquierda vuelve al punto anterior con su zoom y posición
horizontal. El historial es compartido con los enlaces internos y conserva hasta
64 posiciones. Las entradas sin destino interno no producen un salto ni abren
aplicaciones externas.

## Implementación y límites

La lectura del índice guarda metadatos simples del destino, sin cargar sus páginas
ni enviar handles de PDFium a la interfaz. La entrada del árbol identifica al
marcador, de modo que distintos marcadores de la misma página pueden tener
coordenadas diferentes. Solo al activar uno se carga la página elegida en el worker.

Índice y enlaces internos comparten la conversión de coordenadas. Una coordenada
XYZ omitida conserva la coordenada PDF anterior; las coordenadas fuera
de los límites de la página destino se acotan. El resultado se descarta si pertenece a otro documento
o si una interacción de navegación posterior lo dejó obsoleto. El salto no bloquea
la interfaz mientras se carga la página destino.

## Modos de ajuste

Ambos comparten la conversión de posición. Los ajustes de zoom de la tabla se
aplican a los enlaces internos; los marcadores conservan el modo de lectura:

| Destino | Resultado |
| --- | --- |
| XYZ | Posición indicada y zoom positivo; cero/null conserva el zoom |
| Fit | Página completa, con margen de 24 píxeles por lado |
| FitH | Ancho de la página y coordenada superior indicada; sin coordenada conserva la posición vertical |
| FitV | Alto de la página y coordenada izquierda indicada; sin coordenada conserva la posición horizontal |
| FitR | Rectángulo indicado, con margen de 24 píxeles por lado |
| FitB | Caja de contenido de la página completa |
| FitBH | Ancho de la caja de contenido y coordenada superior indicada; sin coordenada conserva la posición vertical |
| FitBV | Alto de la caja de contenido y coordenada izquierda indicada; sin coordenada conserva la posición horizontal |

Los ajustes se calculan para el área de lectura al activar el destino. El zoom se
limita al intervalo del lector, 25–400%; las páginas extremas pueden no caber
completas cuando se alcanza un límite. El presupuesto de renderizado sigue vigente.
Fit, FitB y FitBH centran horizontalmente la página; FitR, FitV y FitBV anclan su
borde izquierdo, y todos se sitúan al inicio vertical de la vista continua.
Alt+Izquierda recupera el zoom y la posición anteriores al salto.

La caja de contenido se obtiene con `FPDF_GetPageBoundingBox` al activar el destino;
si la página no informa una caja válida se usa la página completa. El rectángulo de
FitR se acota a los límites de la página. Cuando FitH/FitBH omiten su coordenada
superior, o FitV/FitBV su coordenada izquierda, el lector conserva el desplazamiento
actual en ese eje al visitar la página destino. PDFium distingue coordenadas
ausentes pero informa `null` como cero en estos modos. Para resolver esa ambigüedad,
el auxiliar carga QPDF solo al navegar, lee el arreglo original y conserva la
diferencia entre cero y `null`. El marcador se identifica por su ruta de índices
de hermanos; el enlace por el índice real de su anotación. Soporta destinos
directos y con nombre, objetos comprimidos y documentos cifrados.

XYZ conserva también las coordenadas omitidas que PDFium sí identifica. Se toma
la posición de la vista en coordenadas PDF y se transforma sobre la página destino,
incluidas rotaciones intrínsecas diferentes. No se conserva por error el scroll
global de la página de origen. Si falla la inspección de un destino ambiguo se
informa que no se pudo acceder, sin reinterpretar silenciosamente `null` como cero.

## Verificación

- `outline-test.exe`: metadatos XYZ, resolución de la página y transformación
  de regreso a coordenadas PDF; coordenadas X/Y omitidas, rotación/recorte y
  destinos inválidos. Verifica FitR contra su rectángulo, FitB/FitBH/FitBV contra
  la caja de contenido y el zoom resultante de los cuatro modos. Verifica además
  que FitH/FitV/FitBH/FitBV sin coordenada marquen el eje a conservar y que un
  cero explícito no se trate como omitido. La prueba de bajo nivel documenta la
  ambigüedad de PDFium antes de la corrección aplicada por el worker. Conserva
  las pruebas de límites, ciclos, cancelación, títulos Unicode y acciones inactivas.
- `benchmark-open.ps1 -Outline`, con `outline.pdf` y `rotated-outline.pdf`:
  controles nativos del árbol, activación de una entrada y Enter, navegación asincrónica a XYZ
  con zoom 300%, regreso por el historial, entradas inactivas, descarte de resultados
  atrasados y reapertura con limpieza del árbol. Tres comprobaciones por ejecución.
- Las pruebas de enlaces internos/web verifican que el helper compartido conserve
  su comportamiento anterior. Todo se ejecuta con ventanas ocultas y PDF sintéticos.
- `benchmark-open.ps1 -Destinations`: variantes de Fit, FitH, FitV, XYZ (zoom
  200% y cero), FitR, FitB, FitBH y FitBV, incluidas las de coordenada cero
  explícita (FitH/FitV/FitBH/FitBV 0), repetidas con rotación y CropBox. Comprueba
  las dimensiones resultantes, el zoom, regreso, entrada inactiva y reapertura.
  `outline-test.exe` verifica además los cálculos con un área conocida, los límites
  y los ejes a conservar de las coordenadas omitidas.
- `source-test.exe`: integración completa con el worker, QPDF y el transporte
  aislado. Distingue cero/null en cinco modos, índice anidado y enlaces, destinos
  con nombre, objetos comprimidos y cifrado AES-256, rutas Unicode y rotaciones
  diferentes. Evidencia: [cancellable-source.md](cancellable-source.md).

El clic único y los accesos del panel integrado se verificaron con un fixture en
la ventana visible. Pendiente manual: percepción de llegada en más documentos y
escalado a distintos DPI.

## Resaltado de secciones en una misma página — 2026-12-01

Se reprodujo con un PDF real de cuatro páginas y siete marcadores: al abrir la
primera sección, Chucao resaltaba otra sección posterior de esa misma página.
La selección de sección actual comparaba solo páginas y tomaba el último marcador
en el orden del árbol. El salto sí respetaba las coordenadas del destino.

Ahora se elige el destino más cercano anterior al punto de lectura, comparando
página y posición vertical visual. El worker adjunta una transformación pequeña
de coordenadas a los bitmaps y destinos ya cargados; incluye rotación y CropBox.
No hay llamadas a PDFium desde la interfaz ni carga adicional de páginas. La
geometría se conserva al cambiar de zoom y se limpia al cambiar de documento.
Las secciones aún sin geometría no se adivinan durante la carga de la página.

Verificación: nueve saltos del PDF real (sus siete entradas y dos regresos),
posición contra las coordenadas originales, resaltado, desplazamiento sin clic y
conservación del ajuste al ancho. Se inspeccionaron capturas del render real de
Chucao; documento y capturas permanecen locales en archivos ignorados. El último
marcador de ese PDF contiene Y=994,25 en una página de alto 842: apunta fuera de
ella y se acota a su borde superior. No se intenta inferir otro destino por título.

`outline-test.exe` añade casos sintéticos de varias secciones en una página,
marcadores fuera de orden, regreso, geometría pendiente y coordenadas fuera de
página. También compara la transformación almacenada con la resolución del
destino en páginas normales y rotadas/recortadas. El target CMake de `layout-test`
declara UTF-8 para interpretar correctamente su prueba de palabras acentuadas,
igual que la compilación mediante `build.cmd`.

La suite completa `scripts/test-reader.ps1 -Executable cmake\Release\Chucao.exe`
pasó después de recompilar sus herramientas de prueba, incluidos los destinos
XYZ/Fit y las variantes con rotación/recorte, enlaces, búsqueda, contraseñas,
pestañas, sesión, interfaz y asociación temporal de prueba.

## Texto de la fila al activar un marcador

Al activar «1. Agente Dev» en el PDF de prueba, el documento llegaba al título
pero la fila resaltada podía quedar sin texto. El cambio de Gemini Neon dibuja
el fondo, el título, el indicador de lectura y el foco juntos en cada fila.
El control de Windows sigue gestionando la jerarquía, la selección y el teclado.
Se verificaron los siete marcadores del PDF y dos saltos de regreso. Las capturas
de «1. Agente Dev» muestran el título visible tanto con el foco en el índice
como con el foco en el documento.
