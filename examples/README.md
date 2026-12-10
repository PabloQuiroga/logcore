# Ejemplos

Ejemplos mínimos e independientes que consumen la API pública instalada de LogCore.

## Requisitos

- LogCore instalado en un prefijo local (`cmake --install ... --prefix <prefix>`).
- CMake >= 3.20.
- Compilador C17 (ejemplo C) y C++11 (ejemplo C++).

## Ejemplo C (`c-basic`)

```bash
cmake -S examples/c-basic -B /tmp/logcore-c-basic \
  -DCMAKE_PREFIX_PATH=<prefix>
cmake --build /tmp/logcore-c-basic --config Release
/tmp/logcore-c-basic/logcore_c_basic
```

## Ejemplo C++ (`cpp-basic`)

```bash
cmake -S examples/cpp-basic -B /tmp/logcore-cpp-basic \
  -DCMAKE_PREFIX_PATH=<prefix>
cmake --build /tmp/logcore-cpp-basic --config Release
/tmp/logcore-cpp-basic/logcore_cpp_basic
```

Ambos ejemplos usan únicamente headers públicos (`<logcore/logcore.h>`) y enlazan `LogCore::LogCore`.
