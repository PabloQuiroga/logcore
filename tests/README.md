# Tests

Esta carpeta contiene la infraestructura de verificación de LogCore.

## Estructura

```text
tests/
  third_party/unity/   # Unity vendorizado, versión fijada
  unit/                # pruebas unitarias (Unity + CTest)
  integration/         # reservado para pruebas de integración
```

Los tests no forman parte de la biblioteca instalada ni de su API pública.

## Habilitación

La configuración de tests se habilita con:

```bash
cmake -S . -B build -DLOGCORE_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

La opción `LOGCORE_BUILD_TESTS` está definida en `docs/specification.md` RNF-008.

## Smoke test de infraestructura

`tests/unit/test_unit_smoke.c` verifica únicamente que Unity y CTest estén correctamente integrados. No verifica ningún requisito funcional o no funcional (`N/A`); por eso no lleva identificador `RF`/`RNF`.

Los tests derivados de requisitos deberán crear su historia de usuario en `docs/user-stories/` y referenciar el `RF`/`RNF` correspondiente en el caso de prueba.
