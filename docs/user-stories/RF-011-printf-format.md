# RF-011 — Formato printf

## Metadatos

- **Requisito:** RF-011
- **Fuente:** `docs/specification.md` §4 (RF-011), §5.3.4 (`logcore_logger_log`)
- **Estado:** En análisis
- **Rama:** `rf/RF-011-printf-format`
- **Diseño:** `docs/design/core-logger.md` (pendiente de detalle específico), `docs/design/formatting.md`
- **ADR:** (sin ADR específico)
- **Tests:** `tests/unit/test_logger_log_filter.c` (casos existentes de formato inválido) / test dedicado a definir

## Historia de usuario

Como consumidor de LogCore,
quiero que la API valide la cadena de formato `printf` según ISO C17 antes de formatear,
para recibir un rechazo claro ante formatos inválidos y evitar comportamiento indefinido por uso incorrecto del formato.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** se aceptan especificadores de formato definidos por ISO C17.
- [ ] **CA-2:** se usa `vsnprintf()` y se respeta la longitud devuelta (integración con formateo).
- [ ] **CA-3:** se rechaza `%n`.
- [ ] **CA-4:** se rechazan formatos posicionales (por ejemplo `%2$d`).
- [ ] **CA-5:** se rechazan extensiones GNU/POSIX/específicas de compilador.
- [ ] **CA-6:** se rechazan especificadores sintácticamente inválidos, incompletos, modificadores de longitud sin conversión y combinaciones sintácticas inválidas.
- [ ] **CA-7:** se reconoce correctamente `%%`.
- [ ] **CA-8:** el parser no realiza asignaciones de memoria y no evalúa argumentos variádicos.
- [ ] **CA-9:** el parser no valida compatibilidad tipo/argumento (responsabilidad del consumidor).
- [ ] **CA-10:** argumentos `%s` deben ser punteros válidos, no NULL y cadenas terminadas en NUL (contrato del consumidor; no validable de forma segura por el parser).
- [ ] **CA-11:** no se realizan cambios globales de locale.

## Análisis detallado de cambios incluidos

- **Parser interno (`src/core/logcore_core.c` o módulo interno dedicado):** reemplazar/endurecer la validación mínima actual para cubrir la gramática ISO C17 requerida por RF-011.
- **Integración en `logcore_logger_log` / `logcore_internal_log_v`:** mantener rechazo previo al formateo cuando el formato sea inválido (estado de resultado/diagnóstico coherente con contrato existente).

## Fuente de alcance

- Este PR cubre la validación/parser de formato de RF-011.
- RF-012 (límites de tamaño/overflow/truncamiento silencioso) se trata por separado.
- RF-013 (errores de escritura) se trata por separado.

## Pendiente / fuera de alcance

- Validación semántica de tipos de argumentos variádicos (prohibido/no objetivo).
- Validación en runtime de punteros `%s` (no segura).
- Cobertura exhaustiva de toda la gramática ISO C17 en una sola iteración (se incrementará por casos).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Rechaza `%n` | unit | RF-011 | Pendiente | ya existe caso parcial; consolidar. |
| Rechaza formato posicional | unit | RF-011 | Pendiente | `%2$d` / `$`. |
| Rechaza especificador incompleto | unit | RF-011 | Pendiente | fin de cadena tras `%`. |
| Acepta `%%` | unit | RF-011 | Pendiente | no debe rechazarse. |
| Rechaza modificador de longitud sin conversión | unit | RF-011 | Pendiente | ej. `%hh`/`%l` al final. |
| Rechaza especificador inválido | unit | RF-011 | Pendiente | combinación sintáctica inválida. |
| Acepta conversiones ISO C17 válidas básicas | unit | RF-011 | Pendiente | `d,i,u,x,X,o,c,s,p,f,e,g,a` con flags/width/precision/length válidos. |
