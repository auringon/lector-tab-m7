#!/bin/sh
# Ejecuta lector-pc (compilando si hace falta): lector-pc.sh subcomando args...
aqui=$(cd "$(dirname "$0")" && pwd)
bin="$aqui/rs/target/release/lector-pc"
[ -x "$bin" ] && [ -z "$(find "$aqui/rs/src" "$aqui/rs/Cargo.toml" -newer "$bin" 2>/dev/null)" ] || sh "$aqui/construir-rs.sh" || exit 1
exec "$bin" "$@"
