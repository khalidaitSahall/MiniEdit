# MiniEdit - Tiny Text Editor Under 1 MB

> A tiny, fast and stable text editor for Windows. One single EXE file. No installation.
> محرر نصوص صغير وسريع ومستقر لويندوز. ملف EXE واحد. من دون تثبيت.

**[⬇️ Download v1.0.0 - تحميل سريع](https://github.com/khalidaitSahall/MiniEdit/releases/tag/v1.0.0)**

![MiniEdit](MiEit.PNG)

---

## Two versions, one idea / نسختان، فكرة واحدة

MiniEdit is not one program. It is one idea, built twice, to prove that a great editor does not need to be heavy.

| Version | Folder | Built in | File | Size |
| --- | --- | --- | --- | --- |
| **MiniEdit v1** | `MiniEdit v1` | Rust | MiniEdit-windows-64bit.exe / MiniEdit-32bit.exe | ~900 KB |
| **MiniEdit v2 - MiEit-Sample** | `MiniEdit v2` | Pure C | MiEit-Sample.exe | **70.5 KB** |

- **v1** is the full, stable editor. Recommended for daily use.
- **v2** is the ultra-light sample. Built in pure C to show what C can do with Win32 alone.

> ميني ايديت ليس برنامجا واحدا، بل فكرة واحدة بُنيت مرتين.
> - **v1** هي النسخة الكاملة والمستقرة، مبنية بـ Rust. موصى بها للاستعمال اليومي.
> - **v2** هي النسخة الخفيفة جدا، مبنية بلغة C النقية. اسم ملفها MiEit-Sample.exe.

---

## English

### Looking for a text editor smaller than 1 MB? You found it.

**No Electron. No 200 MB download. No installation.** Just double-click and write.

Perfect for:
- Old and weak computers - 1 GB RAM, 2010 laptop
- USB stick - carry your editor everywhere
- Students and beginners
- Quick notes and code: TXT, RS, PY, C, HTML, CSS, JS

### Download

**[⬇️ Download v1.0.0 from Releases](https://github.com/khalidaitSahall/MiniEdit/releases/tag/v1.0.0)**

| File | Version | For who? |
| --- | --- | --- |
| **[MiEit-Sample.exe](https://github.com/khalidaitSahall/MiniEdit/releases/download/v1.0.0/MiEit-Sample.exe)** | v2 - Pure C - 70.5 KB | Smallest version, C lovers, testing |
| **[MiniEdit-windows-64bit.exe](https://github.com/khalidaitSahall/MiniEdit/releases/download/v1.0.0/MiniEdit-windows-64bit.exe)** | v1 - Rust - 952 KB | Modern computers, Windows 10 / 11, 64-bit - Recommended |
| **[MiniEdit-32bit.exe](https://github.com/khalidaitSahall/MiniEdit/releases/download/v1.0.0/MiniEdit-32bit.exe)** | v1 - Rust - 927 KB | Old computers, 32-bit, also works on 64-bit |

> No console window. No installer. Just the editor.

### Features

**Both versions:**
- File: New, Open, Save, Save As
- Line numbers - synced with scrolling
- Find & Replace
- Dark Mode / Light Mode, Word Wrap ON / OFF
- Status bar: Line and Column
- Stable - Built on Win32, no crash

**v1 - Rust - full editor:**
- Right-click menu: Copy, Paste, Select All, Format Code, Encoding UTF-8 / ASCII
- Format Code, Auto-Indent, Auto-Format on Paste

**v2 - C - MiEit-Sample:**
- Hex View & Hex Edit
- Encoding support - to display any language correctly
- Ultra-light - only 70.5 KB

### How to use

1. Download the file you want from Releases
2. Double-click
3. Write, then File - Save

### How to build

**v1 - Rust - folder `MiniEdit v1`:**
Requirements: Rust and cargo-zigbuild
