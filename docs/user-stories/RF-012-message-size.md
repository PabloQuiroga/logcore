# RF-012 — Tamaño de mensajes

## Metadatos

- **Requisito:** RF-012
- **Fuente:** `docs/specification.md` §4 (RF-012), §5.3.4 (`logcore_logger_log`)
- **Estado:** Implementada (contrato base cubierto; overflow defensivo en record)
- **Rama:** `rf/RF-012-message-size`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/formatting.md`
- **ADR:** `docs/adr/0003-result-and-diagnostic-model.md`, `docs/adr/0004-format-validation-before-vsnprintf.md`
- **Tests:** `tests/unit/test_message_size.c` (CTest: `message_size`, labels `unit;RF-012`)

## Historia de usuario

Como consumidor de LogCore,
quiero que el tamaño de los mensajes se determine y valide con las reglas de la especificación,
para evitar truncamiento silencioso, overflow y distribución de registros incompletos.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** no existe límite artificial ni máximo de tamaño configurable impuesto por LogCore.
- [ ] **CA-2:** el tamaño queda limitado solo por recursos, representación de `size_t`, representación de `int` devuelto por `vsnprintf()` cuando corresponda, y restricciones reales de plataforma/allocación.
- [ ] **CA-3:** se usa la longitud devuelta por `vsnprintf()`, nunca `strlen()`, para determinar la longitud del mensaje formateado.
- [ ] **CA-4:** el terminador NUL final no forma parte del registro.
- [ ] **CA-5:** se comprueba overflow en todos los cálculos/expansiones, incluida la reserva de espacio para terminadores.
- [ ] **CA-6:** no se permite truncamiento silencioso.
- [ ] **CA-7:** si no es posible completar el formateo o la expansión del registro, se informa error y no se distribuye un registro incompleto.

## Análisis detallado de cambios incluidos

- **`src/core/logcore_core.c`:** revisar/ajustar el camino de formateo de mensaje y expansión de registro para cumplir RF-012 (retorno de `vsnprintf`, overflow de `size_t`/`int`, reserva de terminador, sin truncamiento).
- **Tests unitarios:** casos que ejerciten los límites/errores observables sin asumir límites artificiales.

## Fuente de alcance

- Este PR cubre RF-012 (tamaño/overflow/truncamiento del mensaje y expansión de registro).
- RF-011 ya cubrió la validación sintáctica del formato.
- RF-013 (errores de escritura de sinks) se trata por separado.

## Pendiente / fuera de alcance

- Casos dependientes de tamaños extremos no reproducibles de forma portable en CI.
- Cambios de API pública (no requeridos por RF-012).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Usa longitud de `vsnprintf` y entrega mensaje completo | unit | RF-012 | Pasando | custom sink captura record completo. |
| NUL no forma parte del registro entregado al sink | unit | RF-012 | Pasando | record termina en `\n`, sin bytes NUL. |
| Error de formateo (`vsnprintf < 0`) no distribuye registro | unit | RF-012 | Aceptada (limitación) | No portable provocar `vsnprintf < 0`; la rama existe y retorna error sin distribuir. |
| Overflow extremo en cálculo/reserva | unit | RF-012 | Aceptada (limitación) | Hardening defensivo agregado (`size_t` overflow guard); sin caso portable que fuerce overflow. |
