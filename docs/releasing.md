# Publicar una versión

GitHub Actions compila, prueba y publica. Subir una etiqueta `vX.Y.Z` es la orden de
publicar: no hace falta subir archivos a mano.

## Pasos

1. El día de la publicación, fijar versión y fecha:

   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/prepare-release.ps1 -Version X.Y.Z
   ```

2. Escribir las novedades en `docs/releases/X.Y.Z.md`. Es el texto que verá el usuario
   en GitHub; los SHA-256 se agregan solos.
3. Revisar que no falte nada:

   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/verify-release.ps1
   ```

4. Llevar el commit a `main` y esperar el CI en verde.
5. Hacer las validaciones manuales pendientes de [TODO.md](TODO.md) con el instalador
   que el CI deja como artefacto `chucao-dist`.
6. Etiquetar y subir la etiqueta:

   ```powershell
   git tag -a vX.Y.Z -m "Chucao X.Y.Z"
   git push origin vX.Y.Z
   ```

## Qué hace el workflow

`release.yml` ejecuta el mismo trabajo que `ci.yml` y publica solo si termina bien:

1. `verify-release.ps1 -Tag` comprueba que la etiqueta coincida con la versión, esté en
   `main`, tenga la fecha del día y sus novedades escritas.
2. Descarga las dependencias verificadas por SHA-256 y compila con CMake.
3. Ejecuta las pruebas de consola y de interfaz, empaqueta y prueba el paquete.
4. `publish-release.ps1` toma **esos mismos archivos**, sin recompilar, los sube a un
   borrador, comprueba que estén completos y recién entonces publica.

Archivos publicados: `Chucao-X.Y.Z-setup.exe`, `Chucao-X.Y.Z-win-x64.zip`,
`Chucao-X.Y.Z-symbols.zip` y `SHA256SUMS.txt`.

## Si algo falla

- **Falla el CI:** no se publica nada. Corregir en `main`, borrar la etiqueta y crearla
  de nuevo sobre el commit corregido.
- **Falla la subida:** queda un borrador que los usuarios no ven. Volver a ejecutar el
  trabajo «Publicar» desde GitHub.
- **Una versión publicada no se reemplaza.** Publicar otra con un número mayor.

## Exigir el CI en `main`

El workflow impide publicar sin pruebas, pero no impide subir cambios a `main`. Para
eso, en GitHub: **Settings → Rules → Rulesets**, regla para `main` con *Require status
checks to pass* y el control **Compilar y probar**. Los cambios tendrán que entrar por
pull request o desde un commit que ya haya pasado el CI.

## Leer un cierre inesperado

Descargar `symbols.zip` de la misma versión, extraerlo junto al `.dmp` y abrir el volcado
con Visual Studio o WinDbg. Los PDB de otra compilación no sirven, aunque el código sea
el mismo.
