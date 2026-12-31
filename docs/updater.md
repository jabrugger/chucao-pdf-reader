# Buscar actualizaciones al abrir — 2026-12-03

Chucao puede consultar, al abrirse, si hay una versión nueva publicada en GitHub.
La opción está **desactivada por defecto** y se activa en **Opciones → Buscar
actualizaciones al abrir**. De forma opcional (también **desactivada por
defecto** y disponible solo en la versión instalada, no en el ZIP portable), se
puede activar **Descargar e instalar automáticamente**. No envía telemetría.

## Comportamiento

- Al arrancar (solo si la opción está activada y como máximo una vez por día), o
  al pulsar **Buscar ahora** en Opciones, un hilo corto consulta
  `github.com/<owner>/<repo>/releases/latest` mediante `HEAD` sin seguir
  redirecciones, lee el header `Location` (`.../releases/tag/<tag>`) y compara el
  tag publicado con `CHUCAO_VERSION_STRING`. Esto evita el límite de 60 req/h sin
  autenticar de `api.github.com`.
- Si **Descargar e instalar automáticamente** está desactivada (o en el ZIP
  portable), aparece un aviso que abre `/releases/tag/<tag>` en el navegador
  predeterminado.
- Si **Descargar e instalar automáticamente** está activada en una copia
  instalada (`unins000.exe` junto a `Chucao.exe`):
  1. Descarga `SHA256SUMS.txt` desde la release (solo HTTPS en hosts permitidos
     de GitHub) y busca el hash de `Chucao-<versión>-setup.exe`. Si falta o no
     es válido, vuelve al aviso clásico del navegador.
  2. Descarga `Chucao-<versión>-setup.exe` en
     `%LOCALAPPDATA%\ChucaoPDFReader\updates\` mediante archivo temporal atómico
     y verifica su SHA-256 con Windows CNG (`bcrypt.h`).
  3. Pregunta al usuario si desea instalar ahora:
     - **Sí:** guarda estado de lectura, ventana y una sesión de reapertura de
       un solo uso (`update-reopen.dat`), ejecuta el instalador en modo
       `/SILENT` con `/RELAUNCH=1` y cierra Chucao; al finalizar, se reabre en
       las mismas pestañas y posiciones.
     - **No:** registra la actualización en `pending-update.dat`. En el próximo
       arranque de Chucao, si no hay otra instancia de `Chucao.exe` abierta,
       revalida el SHA-256, borra `pending-update.dat` para evitar bucles y
       ejecuta el instalador silencioso. Los documentos pedidos en ese arranque
       se guardan antes en `update-reopen.dat` y se abren al terminar. Hasta la
       0.2.28 viajaban en `/RELAUNCHARGS`, donde Inno Setup quita las comillas y
       parte las rutas con espacios; el instalador todavía acepta ese parámetro y
       repone las comillas cuando se trata de un solo documento existente.
- En el chequeo automático al abrir, cualquier fallo (sin red, DNS, TLS, HTTP
  404/429, timeout o respuesta inválida) es silencioso; en **Buscar ahora**, se
  informa en el diálogo si estás al día o si no se pudo comprobar.

## Requisito para publicar releases

Cada release en GitHub debe adjuntar `SHA256SUMS.txt` junto a
`Chucao-<versión>-setup.exe`. El workflow de [publicación](releasing.md) lo hace y
publica recién cuando todos los archivos están subidos. Sin ese archivo,
la descarga automática no ejecuta ningún binario y ofrece abrir la release en el
navegador.

## Alcance y garantías

- **Opt-in en dos niveles.** `updates=0` y `auto_update=0` por defecto en
  `settings.dat`.
- **Integridad obligatoria.** Todas las redirecciones se validan como HTTPS en
  hosts de GitHub y nunca se ejecuta un instalador sin coincidencia exacta de
  SHA-256.
- **Sin telemetría.** No se envían identificadores únicos ni datos del usuario.

## Implementación

- `src/updater.h`: fragmento que usa WinHTTP (`winhttp.lib`) para el `HEAD` con
  `WINHTTP_DISABLE_REDIRECTS`, extrae el tag del header `Location` (y mantiene
  `FromReleaseJson` para `--benchmark-updates`) y compara versiones numéricamente
  (`v9.9.9` > `0.2.9`).
- `UpdateChecks` administra un único hilo y conserva la propiedad de los resultados.
  La interfaz consulta el resultado con un temporizador, sin enviar punteros a
  ventanas. Al cerrar Opciones se invalida su consulta. Al terminar el proceso,
  se espera al hilo antes de liberar sus recursos. El cierre de la ventana es
  inmediato, aunque el proceso puede esperar a que finalice la petición WinHTTP.
- La opción aparece en el diálogo de Opciones como una casilla más
  (`IDC_SETTINGS_UPDATES`).

## Verificación

El diagnóstico `--benchmark-updates <json> <informe>` evalúa un payload local con
el mismo parser y comparador, sin red. La suite lo ejecuta dos veces (tag `v9.9.9`
→ `newer=true`, tag `v0.0.1` → `newer=false`) y comprueba el informe. La
persistencia de la preferencia se cubre en `preferences-test.exe`.

Pendiente de validación manual: el aviso real con una release publicada y el
comportamiento con proxy/firewall corporativo.
