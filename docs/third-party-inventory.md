# Inventario de terceros

Inventario requerido por `docs/specification.md` §18.2.

Estado actual: **Unity está incorporado como framework de testing**.

> RNF-013 establece que Unity será el framework de unit testing, vendorizado en `tests/third_party/unity/` con una versión fijada. No se incorporan otros componentes de terceros.

| Nombre | Versión | Licencia | Propósito | Procedencia | Ubicación / incorporación | Estado de mantenimiento |
|---|---|---|---|---|---|---|
| Unity | v2.7.0 | MIT | Framework de pruebas unitarias | [ThrowTheSwitch/Unity](https://github.com/ThrowTheSwitch/Unity), tag `v2.7.0` | Vendorizado en `tests/third_party/unity/`; subconjunto mínimo (`src/unity.c`, `src/unity.h`, `src/unity_internals.h`) y `LICENSE.txt` | Activo; release estable verificada desde GitHub |
