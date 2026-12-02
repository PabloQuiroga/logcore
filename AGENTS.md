# AGENTS.md — Instrucciones de trabajo del repositorio

Este archivo define **cómo trabajar en LogCore**. No define requisitos, diseño ni contratos de API: esos corresponden a `docs/specification.md`.

## 1. Fuentes de verdad

| Documento | Autoridad | Alcance |
|---|---|---|
| `docs/specification.md` | Producto | Requisitos, contratos de API, arquitectura, criterios de aceptación y alcance del MVP. La sección 12.1 la declara expresamente fuente de verdad. |
| `LICENSE` | Licencia | Texto MIT del proyecto (especificación, sección 18.1). |
| `AGENTS.md` | Operación | Instrucciones específicas de este repositorio. No sustituye ni duplica a las fuentes anteriores. |

### Precedencia

1. Para decidir **qué debe hacer el producto**, manda `docs/specification.md`.
2. Para decidir **cómo se trabaja**, se aplican las reglas de metodología acordadas para el proyecto.
3. Si dos fuentes se contradicen, se busca primero una regla de precedencia en el propio proyecto. Si no existe, se expone el conflicto y se solicita una decisión antes de actuar. Este archivo no resuelve contradicciones por su cuenta.
4. Este archivo no introduce obligaciones nuevas: toda regla aquí presente deriva de las fuentes indicadas y cita su sección de origen.

## 2. Reglas confirmadas

Derivadas de la especificación; se referencian, no se copian.

- **SDD y TDD obligatorios** (sección 12). La especificación manda; las pruebas se escriben antes de la implementación (Red → Green → Refactor). Un requisito no se considera implementado solo por existir código: necesita pruebas y evidencia de validación.
- **Trazabilidad** (secciones 12.1 y 12.4). Los identificadores `RF-xxx` y `RNF-xxx` son estables y no reutilizables. Los casos de prueba deben referenciar los requisitos que verifican. La CI verifica la consistencia.
- **Cambios de requisitos** (sección 12.1). Requieren análisis de impacto, identificación de artefactos afectados, actualización de la especificación y aprobación antes de su implementación.
- **Commits** (sección 19.2). Conventional Commits, mensajes en inglés, tipos `feat`, `fix`, `docs`, `test`, `refactor`, `build`, `ci`, `chore`; `!` o `BREAKING CHANGE:` para cambios incompatibles. La comunicación con el usuario se realiza en español por defecto: es un ámbito distinto de los mensajes de commit en inglés, no un conflicto.
- **Ramas y Pull Requests** (sección 19.1). `develop` es la rama obligatoria de integración; las ramas de trabajo ordinario parten de `develop` y se integran mediante PR hacia `develop`; las releases van de `develop` a `main`; `hotfix/*` parte de `main`, se integra en `main` y luego se sincroniza con `develop`. `main` y `develop` están protegidas contra pushes directos.
- **Alcance** (secciones 3 y 22). El MVP y sus criterios están definidos; las funcionalidades futuras quedan fuera y requieren análisis de impacto y aprobación para incorporarse.
- **Arquitectura y tooling ya decididos en la especificación** (sección 10 y RNF-002 a RNF-007): capas Core / Sinks / Platform / Internal, ISO C17 estricto, CMake mínimo 3.20, target `LogCore::LogCore`, soporte de bibliotecas estática y compartida, y Unity como framework de testing vendorizado. Son requisitos documentados; este archivo no los re-decide ni los amplía.
- **No duplicar**. No copiar requisitos `RF`/`RNF` ni contratos de API en este archivo; referenciar las secciones correspondientes de la especificación.

## 3. Metodología SDD por capas

El desarrollo se organiza en tres capas documentales, alineadas con `docs/specification.md`:

1. **Capa 1 — Especificación y criterios de aceptación**  
   Define el **qué** y el **por qué**: alcance del MVP, requisitos `RF`/`RNF`, contratos públicos, criterios de aceptación y restricciones. Fuente: `docs/specification.md`.

2. **Capa 2 — Diseño y decisiones técnicas**  
   Define el **cómo** conceptual: arquitectura (Core/Sinks/Platform/Internal), decisiones y artefactos de diseño, ADR y trazabilidad. Fuentes: §10 de la spec, `docs/design/`, `docs/adr/`, `docs/traceability.md`.

3. **Capa 3 — Implementación, verificación y automatización**  
   Define el **con qué** y **cómo se verifica**: implementación C17/CMake, pruebas (TDD, unitarias/integración/concurrencia/stress/sanitizers/cobertura), CI, calidad y evidencia de trazabilidad. Fuentes: §11–§13, §20 y artefactos de pruebas/CI cuando existan.

## 4. Pendiente de decisión

No se resuelve aquí. Se registra para no convertirlo en un supuesto silencioso.

_Ninguno pendiente actualmente._

## 5. Decisiones confirmadas

- `.idea/` se ignora completamente en `.gitignore` como configuración local del IDE.
- Los ADR se almacenan en `docs/adr/` como `ADR-NNNN-titulo-corto.md` (4 dígitos, secuenciales, no reutilizables). La plantilla base es `docs/adr/0000-template.md`. Estados permitidos: `Proposed`, `Accepted`, `Rejected`, `Superseded` (especificación §19.4).
- La matriz de trazabilidad vive en `docs/traceability.md` como tabla Markdown con columnas `Req ID`, `Descripción breve`, `Diseño`, `ADR`, `Componentes`, `Tests`, `Estado`, `Evidencia CI`, `Notas` (especificación §12.1, §12.4). Su poblado es un paso separado.
- La documentación pública de API se escribe como comentarios Doxygen (`/** ... */`) en los headers públicos bajo `include/logcore/`, sin configurar generador por ahora. La especificación sigue siendo la fuente de comportamiento; los comentarios se actualizan en el mismo cambio que la API (especificación §15).
- El canal privado de reporte de vulnerabilidades es GitHub Security Advisories del repositorio (especificación §18.4).
- `CONTRIBUTING.md` define las condiciones mínimas de contribución conforme a la especificación §18.3 y §19.
- El inventario de terceros vive en `docs/third-party-inventory.md` con las columnas requeridas por la especificación §18.2; se actualiza ante cualquier incorporación o cambio de componente.
- Los artefactos de diseño viven en `docs/design/`; `docs/design/README.md` define la convención mínima y cada artefacto debe referenciar los `RF`/`RNF` que cubre (especificación §12.1).

## 6. Aplicación práctica

- Leer `docs/specification.md` antes de proponer cualquier cambio de producto.
- Analizar el estado real y el `git status` antes de modificar archivos; preservar cambios ajenos a la tarea.
- Avanzar de a un cambio por vez, explicar la propuesta y pedir aprobación antes de introducir decisiones importantes.
- Si una verificación no puede ejecutarse, indicarlo explícitamente en lugar de presentarla como realizada.
- No ejecutar `push`, `merge`, publicaciones ni otras operaciones remotas sin autorización explícita.
