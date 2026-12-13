# Guía de contribución

Este documento establece las condiciones mínimas para contribuir a LogCore, conforme a `docs/specification.md` §18.3 y §19.

## Licencia de las contribuciones

No se exige Contributor License Agreement (CLA).

Toda contribución externa enviada al proyecto se considera ofrecida bajo los términos de la licencia MIT del proyecto. Al enviar una contribución, su autor declara:

- Tener los derechos necesarios para aportar el contenido.
- Estar autorizado para aceptar que la contribución se distribuya bajo la licencia MIT.
- No incorporar código o materiales de terceros cuyas condiciones de licencia sean incompatibles con la distribución del proyecto.

## Requisitos para contribuciones

Las contribuciones deben:

- Respetar las convenciones y decisiones arquitectónicas del proyecto.
- Incluir pruebas cuando corresponda.
- Mantener la trazabilidad de requisitos.
- Superar las verificaciones obligatorias de CI.
- Ejecutar sanitizers cuando sea relevante (ASan/UBSan/TSan). Ejemplo local: `./scripts/ci-local.sh --sanitizers asan-ubsan --platform macos --build-type Debug --shared OFF`.
- Generar cobertura cuando sea relevante (RNF-018). Ejemplo local: `./scripts/coverage-local.sh --compiler clang --build-dir build-coverage`.
- Mantener el formato C/C++ (`.clang-format`, clang-format 18). Verificación local: `CLANG_FORMAT=clang-format ./scripts/format-check.sh` (o la ruta/binario correspondiente).
- No incorporar dependencias sin justificación y evaluación previa.

## Flujo de trabajo

- Seguir la estrategia de ramas, Pull Requests y commits definida en `docs/specification.md` §19 y las instrucciones operativas de `AGENTS.md`.
- Usar Conventional Commits con mensajes en inglés (§19.2).
- Integrar cambios mediante Pull Requests; `main` y `develop` están protegidas contra pushes directos (§19.1).
- Actualizar documentación, ADR, trazabilidad y ejemplos cuando el cambio lo requiera.

## Releases

- Las releases siguen `docs/specification.md` §14 y §19.1.
- El workflow `.github/workflows/release.yml` se dispara por tag `v*` (o `workflow_dispatch` con `tag`) y publica automáticamente un GitHub Release con artefactos y `SHA256SUMS.txt`.
- Pushear el tag es la acción que dispara la publicación; no se realiza sin confirmación explícita.

## Seguridad

No reportar vulnerabilidades en issues públicos. Usar el canal definido en `SECURITY.md`.
