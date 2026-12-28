#!/bin/sh
# Compila las herramientas de PC en Rust (pc/rs) -> pc/rs/target/release/lector-pc
# Lo llaman cap.sh, hoja.sh y kernel/*.sh si falta el binario. Sin dependencias externas.
aqui=$(cd "$(dirname "$0")" && pwd)
PATH="$HOME/.cargo/bin:$PATH"
command -v cargo >/dev/null 2>&1 || { echo "Falta cargo (Rust). Instalalo con: curl https://sh.rustup.rs -sSf | sh   (o: apt install cargo)" >&2; exit 1; }
cd "$aqui/rs" && cargo build --release --quiet || exit 1
