# Pack

Empaquetador y compresor ultraminimalista.

## Características

- Empaqueta directorios completos
- Compresión RLE integrada
- Preserva estructura de carpetas
- Formato propio simple
- Menos de 400 líneas de C
- Sin dependencias externas
- Muestra ratio de compresión

## Instalación

```bash
gcc pack.c -o pack
```

## Uso básico

```bash
# Empaquetar directorio actual
./pack create proyecto.pack

# Empaquetar directorio específico
./pack create backup.pack /ruta/proyecto

# Ver contenido sin extraer
./pack list proyecto.pack

# Extraer todo
./pack extract proyecto.pack
```

## Comandos

- `pack create <archivo.pack> [dir]` - Crea paquete del directorio
- `pack list <archivo.pack>` - Lista contenido del paquete
- `pack extract <archivo.pack>` - Extrae todos los archivos

## Ejemplo de flujo

```bash
$ ./pack create mi_proyecto.pack src/
Empaquetando src/...
  + main.c (1024 -> 856 bytes)
  + util.c (2048 -> 1432 bytes)
  + helper.h (512 -> 398 bytes)
  + lib/algo.c (3072 -> 2145 bytes)

✓ 4 archivos empaquetados en mi_proyecto.pack (4.56 KB)

$ ./pack list mi_proyecto.pack
Contenido de mi_proyecto.pack:

  main.c (1024 -> 856 bytes, 83.6%)
  util.c (2048 -> 1432 bytes, 69.9%)
  helper.h (512 -> 398 bytes, 77.7%)
  lib/algo.c (3072 -> 2145 bytes, 69.8%)

Total: 4 archivos, 6.50 KB -> 4.56 KB (70.2%)

$ mkdir extracted
$ cd extracted
$ ../pack extract ../mi_proyecto.pack
Extrayendo 4 archivos...
  ✓ main.c
  ✓ util.c
  ✓ helper.h
  ✓ lib/algo.c

✓ Extracción completa
```

## Compresión RLE

Pack usa Run-Length Encoding (RLE) que funciona bien para:
- Código fuente (muchos espacios)
- Archivos de texto
- Datos con patrones repetitivos

**Ejemplo:**
```
Original: "aaaabbbccccc"  (12 bytes)
RLE:      "4a3b5c"        (6 bytes)
```

No es tan eficiente como gzip para archivos binarios, pero es:
- Mucho más simple de implementar
- Suficientemente bueno para código fuente
- Rápido de comprimir/descomprimir

## Casos de uso

**Backup de proyectos:**
```bash
./pack create backup-$(date +%Y%m%d).pack
```

**Distribuir código:**
```bash
./pack create mi_libreria-v1.0.pack src/
# Enviar mi_libreria-v1.0.pack
```

**Compartir con snap:**
```bash
./snap save "versión estable"
./pack create estable.pack .
# Ahora tienes snapshot local + paquete portable
```

**Archivar versiones:**
```bash
./pack create v1.0.pack
./pack create v1.1.pack
./pack create v2.0.pack
```

## Formato del archivo .pack

```
[4 bytes] Magic: "PACK"
[4 bytes] Versión
[4 bytes] Número de archivos
[Índice]  Lista de archivos (path, tamaños, offset)
[Datos]   Archivos comprimidos concatenados
```

Simple y fácil de parsear.

## Ventajas sobre tar/zip

**Ventajas:**
- Mucho más simple (puedes entender todo el código)
- Un solo ejecutable
- Formato propio que puedes modificar
- Código fuente incluido

**Desventajas:**
- Compresión menos eficiente que gzip/bzip2
- No tiene permisos de archivo/timestamps
- Formato no estándar

Pack es ideal cuando quieres algo simple y entendible.

## Combinación con otros tools

```bash
# Empaquetar antes de hacer cambios grandes
./snap save "antes de refactor"
./pack create backup-safe.pack

# Empaquetar proyecto completo
./pack create proyecto-completo.pack

# Compartir con otros
scp proyecto.pack usuario@servidor:/tmp
```

## Limitaciones

- Máximo 1024 archivos por paquete
- Rutas de máximo 512 caracteres
- Compresión RLE (no tan eficiente como gzip)
- No preserva permisos ni timestamps
- Requiere memoria para archivos temporales

Suficiente para la mayoría de proyectos pequeños/medianos.

## Extender pack

El código es simple, puedes agregar:
- Compresión diferente (LZ77, Huffman)
- Encriptación
- Checksums/verificación
- Metadatos adicionales
- Actualización incremental

## Licencia

Dominio público. Úsalo como quieras.