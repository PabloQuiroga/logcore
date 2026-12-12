# RNF-019 — Benchmarks

## Metadatos

- **Requisito:** RNF-019
- **Fuente:** `docs/specification.md` §13 (RNF-019)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #55)
- **Rama:** `rnf/RNF-019-benchmarks`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`
- **ADR:** —
- **Tests:** `tests/bench/bench_logcore.c` (ejecutable manual, no CI gate)

## Historia de usuario

Como mantenedor de LogCore,
quiero benchmarks reproducibles de throughput/latencia/contención,
para evaluar costo y regresiones de rendimiento sin bloquear CI.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Benchmark ejecutable mide throughput y latencia (single-thread).
- [x] Cubre distintas cantidades de sinks (1/2/4).
- [x] Cubre coste de filtrado (mensaje filtrado vs activo).
- [x] Cubre contención entre hilos (2/4 hilos).
- [x] No se ejecuta en CI ni bloquea integración (build opcional `LOGCORE_BUILD_BENCHMARKS`).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Bench throughput/latencia/sinks/filtro/contención | benchmark manual | RNF-019 | Pasando (manual) | `logcore_bench`; parámetros fijos, salida por stdout. |

## Consideraciones

- Resultados dependen de máquina/compilador/build type; usar para comparación relativa.
- No gate de performance en CI por diseño (RNF-019).
