# Actualizar PDFium

Chucao no versiona binarios del motor. `scripts/setup-pdfium.ps1` descarga la
versión fijada en `scripts/dependencies.json` desde [`bblanchon/pdfium-binaries`](https://github.com/bblanchon/pdfium-binaries),
comprueba su SHA-256 y extrae `deps/pdfium`. La compilación enlaza contra
`deps/pdfium/lib/pdfium.dll.lib` y copia `pdfium.dll` junto al ejecutable.

## Versión actual

| Dato | Valor |
| --- | --- |
| Versión | `chromium/8193` (30/11/2026, base de Chrome 160) |
| Plataforma | Windows x64, sin V8 |
| Archivo | `deps/pdfium-win-x64-8193.tgz` |
| URL | `https://github.com/bblanchon/pdfium-binaries/releases/download/chromium/8193/pdfium-win-x64.tgz` |
| SHA-256 | `7af887b8d1644395b5b2f536c67e58c8901e6cd5d3ae78b6d1aa94e6cb92017f` |

## Procedimiento

1. Elegir una versión pública de `pdfium-binaries`. Preferir una que indique la
   revisión de Chromium y que se haya estabilizado; evitar builds de un día. Un
   buen candidato es la última anterior a la rama de una versión de Chrome.
2. Ver las versiones publicadas, sus fechas y sus SHA-256:

   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/check-dependencies.ps1
   ```

3. Actualizar versión, URL y SHA-256 en `scripts/dependencies.json`. No se acepta
   un hash comodín.
4. Comparar `deps/pdfium/include` con la versión nueva: `setup-pdfium.ps1` reemplaza
   la carpeta completa.
5. Ejecutar:

   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/setup-pdfium.ps1
   cmd /c scripts\build.cmd
   ```

6. Revisar `deps/pdfium/VERSION`, `deps/pdfium/LICENSE` y la carpeta
   `deps/pdfium/licenses`. Actualizar [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md)
   si cambió la lista de dependencias.
7. Ejecutar la regresión completa y el empaquetado:

   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/test-reader.ps1
   powershell -ExecutionPolicy Bypass -File scripts/test-package.ps1
   ```

8. Probar manualmente al menos un documento real con contraseña, un enlace
   interno, un enlace web, búsqueda, selección, índice e impresión, porque esos
   flujos dependen del comportamiento del motor.
9. Registrar la versión, el hash, la fecha y el resultado en
   [performance.md](performance.md) cuando se midan tiempos, y en
   [TODO.md](TODO.md) cuando cambie el estado de las validaciones.

## Compatibilidad a revisar

- Firma y semántica de las funciones usadas en `src/` (destinos, texto,
  renderizado progresivo, permisos y metadatos del documento).
- Comportamiento de `FPDFDest_GetView` y `FPDFDest_GetLocationInPage`: el lector
  usa `FPDFDest_GetView` para saber si FitH/FitV/FitBH/FitBV llevan su coordenada
  (presente o ausente) y `FPDFDest_GetLocationInPage` para los campos XYZ. Si
  cambiara la semántica —por ejemplo, que `FPDFDest_GetLocationInPage` dejara de
  ser exclusivo de XYZ o que `FPDFDest_GetView` distinguiera null de cero— habría
  que revisar la lectura de la coordenada omitida.
- Cambios en el tamaño o las dependencias de `pdfium.dll`, y avisos de terceros.
- Que la carga diferida (`/DELAYLOAD:pdfium.dll`) siga funcionando: abrir la
  ventana vacía no debe cargar el motor, y abrir un PDF sí.
- Resultados de la búsqueda y del renderizado con los fixtures sintéticos.

## Reversión

Si la versión nueva falla, restaurar la versión, la URL y el SHA-256 anteriores
en `scripts/dependencies.json` y repetir la instalación y la
compilación. Los binarios no se recuperan de Git.
