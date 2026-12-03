# Historias de usuario por requisito

Este directorio contiene historias de usuario y análisis de trabajo asociados a requisitos de `docs/specification.md`.

## Propósito

- Traducir cada requisito (`RF`/`RNF`) a una unidad de trabajo verificable.
- Registrar análisis de cambios, cobertura de tests y consideraciones futuras.
- Mantener trazabilidad sin duplicar la especificación.

## Fuente de verdad

- **Producto/comportamiento:** `docs/specification.md` (no se copia texto normativo; se referencia por sección/ID).
- **Trazabilidad:** `docs/traceability.md`.
- **Diseño/decisiones:** `docs/design/` y `docs/adr/`.

## Convención

- **Archivo por requisito:** `RF-NNN-titulo-corto.md` o `RNF-NNN-titulo-corto.md`.
- **Rama por requisito:** `rf/RF-NNN-titulo-corto` (o `rnf/RNF-NNN-titulo-corto`), creada desde `develop` e integrada a `develop` mediante Pull Request, conforme a `AGENTS.md` §2.
- **Identificadores:** usar los IDs estables de la especificación; no reutilizarlos.

## Flujo sugerido

1. Crear/actualizar la historia de usuario del requisito.
2. Revisar criterios de aceptación y contratos relevantes en la especificación.
3. Definir el cambio mínimo, cobertura de tests y consideraciones futuras.
4. Implementar con TDD (Red → Green → Refactor) cuando corresponda.
5. Actualizar trazabilidad y evidencia cuando exista implementación/verificación real.

## Plantilla

```md
# RF-NNN — Título corto

## Metadatos

- **Requisito:** RF-NNN
- **Fuente:** `docs/specification.md` §... (referencias relevantes)
- **Estado:** Borrador | En análisis | Aprobada | En progreso | Verificada
- **Rama:** `rf/RF-NNN-titulo-corto`
- **Diseño:** `docs/design/...`
- **ADR:** `docs/adr/...` | N/A

## Historia de usuario

Como <rol>, quiero <capacidad> para <beneficio>.

## Criterios de aceptación

Referenciar los criterios normativos de la especificación; no duplicarlos.

- [ ] CA-1: ...
- [ ] CA-2: ...

## Análisis detallado de cambios incluidos

- **Archivos a crear/modificar:** ...
- **Contratos/API afectados:** referencia a secciones de la spec.
- **Impacto en diseño/trazabilidad:** ...
- **Fuera de alcance:** ...

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| ... | unit/integration/concurrency/stress | RF-NNN | Pendiente/Red/Green | ... |

## Consideraciones futuras

- Riesgos o deuda conocida.
- Dependencias con otros RF/RNF.
- Decisiones pendientes.
```
