# Emuladores locales para pruebas

Esta carpeta usa los núcleos libretro de Genesis Plus GX y Snes9x copiados del entorno local de trabajo de Mega Metroid. Los archivos DLL se mantienen fuera de Git; para reponerlos en esta PC, cópialos desde `C:\proyectos\metroid_genesis\tools\libretro`.

Requiere Python 3. No depende de abrir RetroArch ni de controlar su ventana: los scripts ejecutan el núcleo sin interfaz, aceptan entradas por cuadro y guardan capturas PNG.

Desde `C:\proyectos\Mega_Mario_World`:

```powershell
python genesis/tools/emulators/lr_run.py genesis/out/rom.bin 600 --shot 0 60 599 --out genesis/tools/emulators/shots
python genesis/tools/emulators/snes_run.py smw/smw.sfc 600 --shot 0 60 599 --out genesis/tools/emulators/snes_shots
```

Los binarios son software de terceros (Genesis Plus GX y Snes9x) y conservan sus licencias propias. Los scripts reutilizados para ejecutar núcleos libretro provienen del proyecto Mega Metroid.

Nota: las DLL se copiaron de las que ya estaban disponibles en `C:\proyectos\metroid_genesis\tools\libretro`; no traían metadatos de versión, así que su revisión exacta no está confirmada.
