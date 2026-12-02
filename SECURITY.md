# Política de seguridad

Este documento define el proceso mínimo para reportar y gestionar vulnerabilidades en LogCore, conforme a `docs/specification.md` §18.4 y §18.5.

## Reporte de vulnerabilidades

- **Canal privado:** usar [GitHub Security Advisories](https://github.com/PabloQuiroga/logcore/security/advisories/new) del repositorio.
- Los reportes no deben requerir la publicación de detalles técnicos sensibles en issues públicos.
- No se deben incluir detalles de explotación, pruebas de concepto sensibles ni información que facilite el abuso en issues, pull requests u otros espacios públicos.

## Información útil en un reporte

Cuando sea posible, el reporte debe incluir:

- Descripción del problema y impacto potencial.
- Pasos para reproducirlo o evidencia suficiente para evaluarlo.
- Versiones, plataformas, arquitecturas o configuraciones afectadas.
- Mitigaciones conocidas, si existen.

## Evaluación

Las vulnerabilidades reportadas se evaluarán según:

- Impacto potencial.
- Severidad.
- Posibilidad de explotación.
- Versiones y plataformas afectadas.
- Disponibilidad de mitigaciones.

## Gestión de vulnerabilidades confirmadas

Las vulnerabilidades confirmadas se evaluarán para determinar las medidas correctivas correspondientes. Las correcciones podrán incluir:

- Cambios en la implementación.
- Pruebas de regresión.
- Actualización de documentación.
- Actualización de dependencias afectadas.
- Releases de seguridad.

Las correcciones deberán validarse mediante las pruebas y verificaciones de CI correspondientes.

La publicación de una corrección deberá incluir información suficiente para identificar las versiones afectadas y corregidas, sin divulgar detalles que faciliten la explotación antes de que exista una solución disponible.
