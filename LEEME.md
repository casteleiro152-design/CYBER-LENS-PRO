# CyberLens Pro – Guía de Compilación e Instalación (Windows x64 / REAPER)

**CyberLens Pro** es un único plugin VST3 con dos modos integrados:
- **Modo 1 – Track Node (Pista):** se inserta en cada pista individual (voz, guitarras, bajo, batería, teclados, etc.).
- **Modo 2 – Master Hub (Mezcla):** se inserta en el canal Master para analizar todas las pistas en tiempo real y enviar correcciones dinámicas.

---

## Parte 1: Compilar el VST3 automáticamente con GitHub Actions

1. **Extrae el archivo ZIP** (`CYBERLENS_PRO_PROYECTO.zip`) en una carpeta de tu PC.
2. **Crea un repositorio nuevo en GitHub** (público o privado) sin inicializar con README.
3. **Sube todo el contenido de la carpeta `CYBERLENS_PRO`** al repositorio.
   - *Importante en Windows:* la carpeta `.github` empieza con punto y puede estar oculta. Activa **Mostrar elementos ocultos** en el Explorador de Windows para asegurarte de subir `.github/workflows/build-windows.yml`.
4. **Abre la pestaña `Actions`** en tu repositorio de GitHub.
5. **Ejecuta el workflow** `Build CyberLens Pro VST3 (Windows x64)` (se inicia automáticamente al hacer push, o manualmente con **Run workflow**).
6. **Verifica el resultado exitoso:** espera a que aparezca la marca verde (✓). El workflow compila el VST3, ejecuta las pruebas automatizadas (`MixLensTests.exe`) y comprueba que `CyberLens Pro.vst3` exista.
7. **Descarga el Artifact:** entra a la ejecución completada y descarga `CyberLens-Pro-VST3-Windows-x64`.
8. **Extrae el archivo VST3:** descomprime el Artifact descargado; dentro encontrarás la carpeta `CyberLens Pro.vst3`.
9. **Instala el VST3 en Windows:** copia `CyberLens Pro.vst3` en:
   `C:\Program Files\Common Files\VST3\`
10. **Haz que REAPER lo detecte:** abre REAPER → `Options` → `Preferences` → `Plug-ins` → `VST` → pulsa **Re-scan** → **Clear cache and re-scan** (si es necesario).

---

## Parte 2: Cómo usar CyberLens Pro dentro de REAPER

11. **Inserta CyberLens Pro en cada pista individual** (Voz, Guitarra L, Guitarra R, Bajo, Batería, Keys, etc.).
12. **Configura cada instancia como Track Node:**
    - En el selector superior `Modo`, deja seleccionado **Track Node (Pista)**.
    - Escribe el nombre de la pista si REAPER no lo asigna automáticamente y elige su **Rol de la Pista** (Vocal, Guitar, Bass, etc.).
13. **Inserta una instancia de CyberLens Pro en el canal Master.**
14. **Activa el modo Master Hub:** en el selector superior `Modo`, cambia a **Master Hub (Mezcla)**.
    - *Nota:* debe haber **un solo Master Hub activo** por proyecto. Si abres más de uno, aparecerá una advertencia.
15. **Configura la pista prioritaria:** en el panel inferior `Unmask (Dinámico)`, selecciona el perfil deseado (por ejemplo, `Vocal Priority`).
16. **Habilita y controla Unmask:** activa el interruptor `Unmask (Dinámico)`, elige entre `EQ Dinámica`, `Ducking` o `EQ + Duck`, y ajusta `Reducción`, `Sensibilidad`, `Rango` y `Velocidad`.

---

## Solución de problemas de conexión entre instancias

- **Un Track Node muestra "Sin Master Hub":** verifica que tengas una instancia en el canal Master cambiada a `Master Hub (Mezcla)` y que no esté en bypass en REAPER.
- **REAPER ejecuta plugins en procesos separados (bridging/firewall):** asegúrate de que CyberLens Pro corra en modo nativo dentro del proceso principal de REAPER (clic derecho en el plugin en el FX Browser → `Run as` → `Automatic / Native`).
- **Compilación local opcional:** si tienes Visual Studio 2022 y CMake instalados en Windows, puedes ejecutar `compilar_windows.bat` haciendo doble clic.
