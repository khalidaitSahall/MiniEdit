# MiniEdit
A small, fast, stable text editor for Windows, written in Rust with Win32 API.
Repo: https://github.com/khalidaitSahall/MiniEdit

## Features
- File: New, Open, Save, Save As
- Line numbers, Find, Dark Mode, Word Wrap
- Right-click: Copy, Paste, Select All, Format Code, Encoding
- Format Code, Auto-Indent, Auto-Format on Paste

## Build
cargo zigbuild --release --target x86_64-pc-windows-gnu
Exe in target\...\release\GM.exe - one file, ~900 KB, works on any Windows PC
