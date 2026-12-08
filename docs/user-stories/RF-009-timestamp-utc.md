# RF-009 (soporte) — Timestamp UTC

## Metadatos

- **Requisito:** RF-009 (prerrequisito de formato/salida; timestamp UTC)
- **Fuente:** `docs/specification.md` §4 (RF-009), §8 (paso 15/16), §10.6
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-009-timestamp-utc`
- **Diseño:** `docs/design/formatting.md`, `docs/design/platform.md`
- **ADR:** —
- **Tests:** `tests/unit/test_timestamp.c` (CTest: `timestamp`, labels `unit;RF-009`)

## Historia de usuario

Como mantenedor de LogCore,
quiero obtener y formatear un timestamp UTC determinista para cada registro,
para que la salida use ISO 8601 con milisegundos y el formateo pueda probarse sin depender del reloj real.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** el timestamp se formatea como `YYYY-MM-DDTHH:MM:SS.mmmZ` (UTC, ISO 8601, 3 dígitos de milisegundos).
- [x] **CA-2:** el formateo usa componentes UTC derivados de un punto temporal de plataforma (sin locale, sin conversión local).
- [x] **CA-3:** la obtención del timestamp pasa por una abstracción de Platform; un fallo devuelve `LOG_STATUS_PLATFORM_FAILURE`.
- [x] **CA-4:** el formateo es determinista para una entrada dada y no usa asignación dinámica.
- [x] **CA-5:** la representación incluye ceros de relleno donde corresponda (mes/día/hora/min/seg/ms).

## Análisis detallado de cambios incluidos

- **Platform (`logcore_platform.h/.c`):** agregar tipo/función para obtener tiempo UTC en componentes (segundos de época UTC + milisegundos) o estructura equivalente; permitir inyección en tests (`LOGCORE_BUILD_TESTS`).
- **Internal (`logcore_timestamp.h/.c`):** formatear timestamp a buffer fijo (`YYYY-MM-DDTHH:MM:SS.mmmZ` + NUL) sin `strftime`/locale.
- **Testing:** unit tests de formateo determinista y de mapeo de fallo de plataforma.
- **Sin integración aún en `logcore_logger_log()`** (eso llega con RF-009/distribución real).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Formatea epoch UTC conocida | unit | RF-009 | Pasando | `1970-01-01T00:00:00.000Z`. |
| Formatea fecha/hora con padding | unit | RF-009 | Pasando | campos con ceros. |
| Formatea milisegundos 000/001/999 | unit | RF-009 | Pasando | 3 dígitos. |
| Falla plataforma se propaga como `PLATFORM_FAILURE` | unit | RF-009 | Pasando | hook/inyección. |
| Buffer insuficiente/args inválidos | unit | RF-009 | Pasando | contrato defensivo interno. |

## Consideraciones futuras

- **RF-009:** usará este formateo al construir el registro.
- **RF-003 pipeline:** timestamp se obtiene una sola vez y solo si hay sink aplicable y el procesamiento llega a esa etapa.
- La resolución real puede ser menor a 1 ms; la representación siempre tiene 3 dígitos.
