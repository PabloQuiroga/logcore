# Política de versionado y compatibilidad

Este documento resume la política de compatibilidad de LogCore. La fuente normativa es `docs/specification.md` §14 (versionado, deprecación y releases) y §13.4 (verificación ABI).

## Estado

- Versión actual del proyecto: `0.2.0` (pre-1.0, serie `0.x`).
- Releases publicadas: `v0.1.0`.
- Mientras la versión sea `0.y.z`, la API/ABI puede evolucionar entre versiones minor; se buscará minimizar rupturas, pero la compatibilidad estable se declara a partir de `1.0.0`.

## Superficie pública

La superficie pública cubierta por esta política es:

- Headers públicos bajo `include/logcore/`.
- El target CMake `LogCore::LogCore` y sus archivos de paquete/configuración instalados.
- Símbolos exportados de la biblioteca (ABI) en las plataformas soportadas.
- Contratos documentados de comportamiento, ownership, ciclo de vida, sincronización y resultados (spec §5–§9).

Los símbolos internos (`src/internal/`, nombres no públicos, layout interno no expuesto) no forman parte de la API/ABI estable.

## SemVer

Se usa Semantic Versioning 2.0.0 (`MAJOR.MINOR.PATCH`), según spec §14.1:

- **MAJOR**: cambios incompatibles en API pública o ABI.
- **MINOR**: funcionalidad nueva compatible hacia atrás dentro de la misma major.
- **PATCH**: correcciones compatibles (sin cambios incompatibles de API, ABI ni comportamiento contractual).

## Qué se considera incompatible (breaking)

Ejemplos (no exhaustivos):

- Eliminar o renombrar un símbolo/función/tipo/macro público.
- Cambiar firma, tipos de parámetros/retorno, layout o significado contractual de una API pública.
- Cambiar reglas de ownership/ciclo de vida, sincronización o códigos de resultado de forma incompatible.
- Cambiar ABI de símbolos exportados o layouts de tipos públicos en una misma major.

## Deprecación

Según spec §14.2: no se elimina API pública sin deprecación previa, documentación de alternativa, mantenimiento durante la línea major vigente y eliminación solo en una nueva major.

## Condición para declarar `1.0.0`

Antes de `1.0.0` se requiere al menos:

- Política de compatibilidad publicada (este documento) y alineada con spec §14.
- Baseline ABI `major1` y verificación ABI en las lanes soportadas (RNF-020).
- Gates de calidad acordados (formato, trazabilidad, sanitizers/cobertura según plataforma) en verde.
- Burn-in de la serie `0.x` sin cambios incompatibles pendientes.

**Excepción aprobada (planificación 1.0.0):** se acepta declarar `1.0.0` tras `v0.1.0` y `v0.2.0` publicadas con CI/gates verdes y sin cambios incompatibles pendientes, sin esperar una release `0.x` adicional. La excepción queda registrada aquí para trazabilidad de la decisión.
