# Auditoría — 0.2.21

Revisión del 02/12/2026.

- Actualizador con un hilo administrado y resultados propiedad del servicio.
  Opciones invalida la consulta al cerrarse. La interfaz consulta resultados con
  temporizadores, sin punteros enviados a ventanas destruidas.
- El cierre de la ventana es inmediato. El proceso espera la finalización del
  trabajo WinHTTP antes de liberar el servicio y sus dependencias.
- Se comprueban las seis escrituras adicionales de asociación de PDF.
- El diálogo de contraseña deriva a Windows los mensajes recibidos sin estado.
- La sesión reintenta el reemplazo atómico ante bloqueos transitorios, con un
  máximo de 20 ms de espera adicional.
- La caché de pinceles libera sus handles al terminar el proceso.
- Los métodos de diagnóstico están en reader-diagnostics.h y sus opciones en
  diagnostic-options.h. Continúan compartiendo la unidad de traducción y el
  estado del lector. La separación facilita la lectura, sin prometer compilación
  independiente.
- CI y CTest ejecutan test-console.ps1, que genera fixtures y comprueba los once
  ejecutables de consola, incluido update-test.

Verificado localmente con build.cmd, compilación CMake en Release, test-console,
test-reader, CTest y test-package. La prueba del actualizador simula una consulta
pendiente al cancelar y reemplazar solicitudes, comprueba la entrega única de
resultados y espera al hilo al destruir el servicio durante una consulta.
Los logs locales se guardan en test-results/audit-*.log.

El ZIP se abre, renderiza y muestra Acerca de. El instalador se compila localmente.
La instalación y desinstalación en otra PC continúa como validación manual.

GitHub Actions pasó en el commit 9cf6eb6. Release publicado como v0.2.21,
con instalador y ZIP portable.
