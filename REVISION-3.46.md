# Revisión técnica de 4Tab 3.46

## Archivos modificados respecto al ZIP original

- `4Tab.cpp`
- `4Tab.h`
- `4TabUpdate.cpp`
- `4TabD2D.cpp`
- `4TabD2D.h`
- `README.md`
- `AGENTS.MD`

Los otros 79 archivos originales y sus recursos se conservan sin cambios. Este informe se añade como archivo nuevo para dejar constancia del alcance y de las verificaciones realizadas.

## Cambios realizados

### Actualizador: ZIP y DEFLATE

- Corregida la tabla Huffman fija de DEFLATE: los símbolos 280–287 usan códigos de 8 bits, no de 5. También se acepta correctamente el árbol fijo de distancias con sus dos códigos reservados.
- Endurecido el decodificador frente a árboles Huffman incompletos, longitudes truncadas, bloques almacenados malformados y lecturas/escrituras fuera de límites.
- Se exige que el flujo DEFLATE consuma exactamente los bytes comprimidos declarados.
- La lectura ZIP comprueba EOCD, discos, tamaños y offsets con operaciones basadas en restas para evitar wraparound en x86.
- Se rechazan nombres con NUL incrustado, entradas cifradas, discrepancias entre cabecera local y directorio central y miembros fuera del archivo.
- Se verifica CRC-32 antes de aceptar cualquier miembro extraído.
- El staging de catálogos se limita a nombres exactos `4Tab-xx.ini` con dos letras ASCII; no admite rutas ni sufijos añadidos.

### Actualizador: ejecutable PE, red y concurrencia

- Reforzados los límites del lector PE32/PE32+: `e_lfanew`, cabecera opcional, directorios, tabla de secciones, RVA, suma de offsets y tamaño del recurso VERSIONINFO.
- Se comprueban lecturas fallidas o parciales de WinHTTP y se abortan respuestas que exceden el límite configurado, en vez de tratar un cuerpo incompleto como descarga válida.
- El estado compartido del trabajador (`bRunning`) y la ventana de notificación se intercambian mediante operaciones Interlocked.
- Corregido el mensaje de actualización: ahora inserta la versión descargada, en lugar de mostrar el marcador literal `%s`.
- Añadido un límite al tamaño de la ruta temporal `.new` antes de construir el nombre `.tmp`.

### Find My Mouse y Direct2D

- `timeBeginPeriod(1)` sólo queda marcado como adquirido cuando devuelve éxito; `timeEndPeriod(1)` sólo se ejecuta cuando el programa posee esa solicitud.
- Si falla `SetTimer` durante la activación del foco, se libera inmediatamente la resolución de temporizador y se completa el zoom sin dejar un timer de alta resolución activo. El seguimiento posterior sigue usando los movimientos del ratón.
- Eliminados de `D2dOverlayState` `brushEpoch` y `rtType`, campos que sólo recibían escrituras/resets y nunca se consultaban, junto con sus asignaciones.

### Limpieza y conservación

- Barridos estáticos de funciones y variables globales: no apareció ninguna función completa que pudiera eliminarse con seguridad; los candidatos de baja frecuencia correspondían a prototipos/definiciones o a estado usado indirectamente. Tampoco se confirmó otra variable global de sólo escritura.
- No se encontraron bloques de depuración activos que debieran retirarse. Las menciones a DEBUG en el historial/comentarios se conservaron.
- Se revisaron rutas de liberación de recursos GDI, handles WinHTTP/archivos, temporizadores y objetos COM/D2D. No se identificó otro leak claro que justificara una modificación adicional sin ejecución en Windows.
- No se hicieron microoptimizaciones especulativas ni bifurcaciones por arquitectura: se conservaron los mismos caminos compartidos para Win32/x64/ARM64.

## Verificaciones realizadas

- Compilación del núcleo ZIP/DEFLATE extraído literalmente del fuente con `g++` y ejecución sobre un ZIP de prueba de 12 miembros. Pasan extracción, CRC y rechazos de ruta/offset corruptos.
- 160 flujos DEFLATE generados con distintos niveles, estrategias y patrones (almacenados, fijos y dinámicos): decodificación correcta y comparación de bytes.
- 50.000 entradas DEFLATE malformadas bajo AddressSanitizer y UndefinedBehaviorSanitizer: sin errores de memoria ni comportamiento indefinido.
- Parser VERSIONINFO probado con PE32 y PE32+ sintéticos válidos; ambos devuelven `3.4.5.6`. Variantes con offsets/tamaños corruptos son rechazadas.
- XML de `.vcxproj`, `.vcxproj.filters` y manifiesto MSIX parseado correctamente.
- Confirmada la matriz de seis configuraciones Debug/Release × Win32/x64/ARM64 y C++23 en todas ellas.
- Los diez catálogos conservan 107 claves cada uno, sin duplicados y con paridad entre idiomas.
- Los 86 archivos originales del ZIP se conservan; no se han perdido recursos ni configuraciones.

## Pendiente de validar en Windows

Este entorno no dispone de MSVC, Windows SDK ni ejecución de Windows. Por tanto, no sería honesto afirmar que la aplicación completa ha compilado o que se han probado sus ventanas y recursos en el sistema operativo. Quedan pendientes:

1. Compilar las seis configuraciones reales con MSVC (Win32, x64 y ARM64; Debug y Release).
2. Ejecutar la matriz manual de Alt-Tab, Find My Mouse, Direct2D/GDI, múltiples monitores, DPI y cambios de topología.
3. Hacer pruebas prolongadas en Windows de handles/GDI/COM, cierre durante una descarga y fallos inducidos de temporizador/composición.
4. Medir CPU, memoria y latencia de interacción en hardware x86, x64 y ARM64. No se dispone de benchmarks comparables en este entorno.

Las pruebas portables validan el núcleo binario del actualizador, no sustituyen esas pruebas de integración de la aplicación Windows.

## Segunda pasada: simplificación, recursos y respuesta (4–8)

### Raw Input y mandos HID

- La lectura de `WM_INPUT` conserva un camino rápido de stack alineado de 512 bytes, que cubre los informes habituales sin asignar memoria. Los informes mayores usan un único búfer reutilizable del heap, con límite de 1 MiB y liberación explícita durante `WM_DESTROY`; se evita descartar silenciosamente todo informe que supere los 512 bytes.
- Antes de despachar un `RAWINPUT` se comprueba que la cabecera declara un tamaño válido dentro de los bytes devueltos. Para HID se verifica además que están presentes los dos campos de `RAWHID` y que `dwSizeHid * dwCount` cabe en el bloque declarado, usando división antes que multiplicación para evitar overflow. Sólo entonces se llama a `HidP_*`.
- La inscripción Raw Input incorpora `RIDEV_DEVNOTIFY`. Las notificaciones de retirada y llegada eliminan cualquier entrada cacheada para ese handle; al retirar un mando se libera su `PHIDP_PREPARSED_DATA`, se compacta la tabla y se reinicia la navegación mantenida. Esto evita que las reconexiones consuman permanentemente las ocho entradas o reutilicen una descripción HID antigua.
- El cierre de la caché HID se simplificó: libera los bloques que siguen vivos y pone a cero la tabla completa. Se mantiene la misma representación y el mismo código común para x86, x64 y ARM64.

### Handles y objetos de ciclo de vida

- Si `CreateEventW` tiene éxito pero `CreateThread` falla, `StartCollector` cierra inmediatamente el evento que ya no tendrá consumidor; no queda retenido hasta el cierre.
- El resultado de `WTSRegisterSessionNotification` se guarda y la desinscripción se hace en `WM_DESTROY` únicamente cuando el registro tuvo éxito.
- Al comenzar la destrucción de la ventana principal, el actualizador recibe `UpdSetNotifyWindow(NULL)` para impedir nuevas notificaciones dirigidas a una ventana que se está cerrando.
- El búfer Raw Input ampliado se libera durante el mismo teardown.
- Se actualizaron comentarios y documentación que describían de forma obsoleta el renderer Direct2D, la duración de retención del dispositivo FMM y el tamaño fijo del búfer Raw Input. `4Tab.h` y `README.md` ahora describen la misma preferencia Direct2D; `AGENTS.MD` deja de repetir una regla idéntica.

### Efecto esperado en rendimiento y respuesta

- Los informes Raw Input normales siguen sin asignaciones en el camino de lectura; el fallback dinámico sólo ocurre ante informes fuera del tamaño habitual y se reutiliza en eventos posteriores.
- La limpieza de dispositivos desconectados evita que la caché llegue al límite por reconexiones repetidas y reduce el tiempo de búsqueda en esa tabla.
- Los cambios no añaden hilos, esperas, llamadas a ventanas externas ni operaciones GPU al camino de Alt-Tab. Se conserva el snapshot sin mensajes a otras ventanas.
- No se han introducido intrinsics ni instrucciones específicas de una ISA para el nuevo código: el buffer de stack tiene alineación de 8 bytes y las comprobaciones usan tipos Win32 de ancho fijo. El resto de la política SIMD/compilación existente se mantiene sin forks por arquitectura.
- No hay benchmark Windows disponible en este entorno; por tanto, describo estos efectos como mejoras de ruta y de uso de recursos, no como porcentajes medidos de aceleración.

### Verificaciones de esta pasada

- Los seis pares Debug/Release × Win32/x64/ARM64 siguen declarados en el proyecto; las seis configuraciones mantienen `CompileAsCpp` y C++23.
- `4Tab.vcxproj`, `4Tab.vcxproj.filters`, `4Tab.manifest` y `msix/AppxManifest.xml` se parsean correctamente.
- Los diez catálogos mantienen exactamente 107 claves UI, sin duplicados y con el mismo conjunto de claves.
- Los símbolos nuevos (`GamepadDeviceRemove`, `RawInputDispatch`, el estado WTS y el buffer ampliado) tienen declaración/definición/uso comprobados; la retirada HID, la liberación del buffer y la desinscripción WTS están conectadas a sus rutas de teardown.
- Se conserva el árbol de 87 archivos del proyecto revisado, sin reintroducir los antiguos `.c` gemelos.

### Pendiente

- No hay MSVC ni Windows SDK disponibles aquí: no he podido compilar Win32, x64 o ARM64 ni ejecutar el programa en Windows.
- Siguen pendientes las pruebas de mando HID real (hot-plug, varios mandos y reportes grandes), pruebas prolongadas de handles/GDI/COM y medidas de CPU/memoria/latencia en hardware de las tres arquitecturas.
- La validación estática y portable no sustituye a la ejecución en Windows. No afirmo que estas pruebas de integración estén superadas.
