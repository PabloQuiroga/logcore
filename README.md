# LogCore

Biblioteca de logging en ISO C17, liviana, modular y reutilizable.

> **Estado del proyecto:** en desarrollo (pre-release). La especificación v1.0 está aprobada como baseline. Los RF-001 a RF-016 están implementados con cobertura de pruebas y CI (ver `docs/traceability.md`); el MVP no se considera terminado hasta cumplir `docs/specification.md` §20.2 y §22.

## Objetivo

LogCore busca proporcionar una API pública sencilla para registrar eventos desde aplicaciones C y C++, con énfasis en:

- Portabilidad (macOS, Linux y Windows).
- Ausencia de dependencias externas en tiempo de ejecución.
- Compilación como biblioteca estática y compartida.
- Arquitectura clara, modular y extensible.

Estos puntos describen objetivos de diseño previstos. No deben interpretarse como funcionalidades ya implementadas hasta que existan código, pruebas y evidencia de validación.

## Alcance previsto del MVP

Según `docs/specification.md`, el MVP previsto incluye:

- Logger con niveles de severidad y filtrado por logger/sink.
- Sinks de consola, archivo y personalizados.
- Formato textual estable, timestamps UTC ISO 8601 y escape de contenido.
- Operaciones síncronas con contratos explícitos de concurrencia.
- Gestión explícita de memoria, ownership y ciclo de vida.
- API pública C17 compatible con consumidores C++11.
- CMake, tests automatizados, CI multiplataforma y ejemplos.

## Fuera del MVP

Quedan fuera del MVP inicial: logging asíncrono, rotación automática de archivos, formato JSON, sinks remotos, syslog, plugins/carga dinámica, métricas de rendimiento integradas e integración Java mediante JNA/JNI.

## Estado actual del repositorio

El repositorio contiene la especificación y documentación de diseño/trazabilidad, headers públicos (`include/logcore/`), implementación (`src/`), pruebas (`tests/`), build CMake y CI en GitHub Actions. Aún no incluye ejemplos ejecutables ni una release publicada.

## Documentación

- [Especificación del producto](docs/specification.md)
- [Instrucciones del repositorio](AGENTS.md)
- [Guía de contribución](CONTRIBUTING.md)
- [Política de seguridad](SECURITY.md)
- [Matriz de trazabilidad](docs/traceability.md)
- [ADR](docs/adr/0000-template.md)
- [Convención de diseño](docs/design/README.md)
- [Inventario de terceros](docs/third-party-inventory.md)

## Licencia

[MIT](LICENSE)
