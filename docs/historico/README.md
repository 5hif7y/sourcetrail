# Documentos históricos

Estos documentos salieron de la sesión de Antigravity de julio a septiembre de 2026. Se
conservan por trazabilidad, pero **no describen el estado actual** y algunos tienen
errores. El estado vigente está en `docs/Claude-Code/` y en el plan de la etapa 0
(`docs/Claude-Code/41_etapa0_higiene_2026-12-02.md`).

| Documento | Qué era | Estado |
|---|---|---|
| `alternativa/01–05` | reescritura hipotética en Rust/Tauri/tree-sitter | descartada: el proyecto sigue en C++ modular |
| `rehacer/01–05` | plan de reestructuración en fases 1–4 | superado por el doc 21 (plugins) y el plan actual |
| `PHASE6_DECOUPLING.md`, `PHASE6_HYBRID.md` | desacople de la GUI (opción A) y consumo dual | implementado y reemplazado por F1–F5 (docs 28–31) |
| `API.md` | C-API de la Fase 5 (`libsourcetrail`) | vigente pero mínima; la superficie para agentes será la CLI |
| `CLI_TEST_RESULTS.md` | QA de la CLI de agosto | superado; los conteos actuales están en los docs 03–40 |
| `DEPENDENCIES_COMPARISON.md` | comparación de versiones de dependencias | ver erratas |
| `Gemini-Claude-mixed/` | bitácoras de integración de Python y de C++/Java | ver erratas |

## Erratas conocidas

- **`DEPENDENCIES_COMPARISON.md`** dice que `vcpkg.json` tiene `builtin-baseline`
  `2475cc33…`. No lo tiene; ese commit sólo lo fija el CI. Además, la columna "legacy"
  es una estimación, no una medición.
- **`Gemini-Claude-mixed/python_integration_log.md`** dice que el problema Debug/Release
  de LLVM (`MDd` contra `MD`) es "irreconciliable". Es falso: se resolvió forzando
  `Clang_DIR` al config de Release (19/08 y 03/09; `BUILD_WINDOWS.md`). La "solución" de
  parchear `numbat/dao.py` en site-packages ya no hace falta: alcanza con numbat 0.1.0
  fijado en `requirements.txt` (doc 41 §3).
- **numbat** es de quarkslab, no de petermost, aunque algunos documentos de esa época
  digan lo contrario.
