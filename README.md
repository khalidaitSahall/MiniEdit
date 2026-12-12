# MiniEdit - Tiny Text Editor Under 1 MB

> A tiny, fast and stable text editor for Win. Only about 900 KB. One single EXE file.
> محرر نصوص صغير وسريع ومستقر، حجمه حوالي 900 كيلوبايت فقط.

---

## English

### Looking for a text editor smaller than 1 MB? You found it.

MiniEdit is a tiny, fast and stable text editor for Win. Only about 900 KB. One single EXE file.

**No Electron. No 200 MB download. No installation. No Rust. No Visual C++.**
Just double-click and write.

**Perfect for:**

- Old and weak computers - 1 GB RAM, 2010 laptop
- USB stick - carry your editor everywhere
- Students and beginners
- Quick notes and code: TXT, RS, PY

### Download

Go to Releases and download:

| File | For who? |
| :--- | :--- |
| **MiniEdit-64bit.exe** | Modern computers, Win 10 / 11, 64-bit - Recommended |
| **MiniEdit-32bit.exe** | Old computers, 32-bit, also works on 64-bit |

> No console window. No installer. Just the editor.

### Features

- **File:** New, Open, Save, Save As
- **Line numbers** - synced with scrolling
- **Find** - Search box and Find button
- **Dark Mode / Light Mode**, Word Wrap ON / OFF
- **Status bar:** Line and Column
- **Right-click menu:** Copy, Paste, Select All, Format Code, Encoding UTF-8 / ASCII
- **Format Code** - Tab to 4 spaces, fix indentation
- **Auto-Indent** - Enter after brace or colon indents automatically
- **Auto-Format on Paste** - Paste messy code, it becomes clean
- **Stable** - Built on Win32 EDIT control, no crash

### How to use

1. Download MiniEdit-64bit.exe from Releases
2. Double-click
3. Write, then File - Save

### How to build

Requirements: Rust and cargo-zigbuild

    cargo zigbuild --release --target x86_64-pc-windows-gnu
    cargo zigbuild --release --target i686-pc-windows-gnu

The EXE is in target / release / GM.exe - one file, about 900 KB, works on any Win computer.

### Why MiniEdit?

| Other editors | MiniEdit |
| :--- | :--- |
| 200 MB or more | **About 900 KB** |
| Need installation | **No installation** |
| Need GPU and RAM | **Works on 1 GB RAM** |
| Slow on old PC | **Fast on old PC** |

Keywords: tiny editor, lightweight editor, portable editor, small text editor, under 1mb editor, notepad alternative, fast editor for low end pc

---

## العربية

### هل تبحث عن محرر نصوص صغير جدا، اقل من 1 ميغابايت؟ لقد وجدته.

ميني ايديت هو محرر نصوص صغير وسريع ومستقر لنظام ويندوز. حجمه حوالي 900 كيلوبايت فقط. ملف EXE واحد.

**من دون الكترون. من دون تحميل 200 ميغابايت. من دون تثبيت. من دون راست. من دون فيجوال سي بلس بلس.**
فقط نقرة مزدوجة وابدأ الكتابة.

**مثالي من اجل:**

- الحواسيب القديمة والضعيفة - ذاكرة 1 غيغابايت، حاسوب سنة 2010
- ذاكرة USB - احمل محررك معك اينما ذهبت
- الطلاب والمبتدئون
- الملاحظات السريعة والاكواد: TXT و RS و PY

### التحميل

اذهب الى Releases وحمل:

| الملف | لمن؟ |
| :--- | :--- |
| **MiniEdit-64bit.exe** | الحواسيب الحديثة، ويندوز 10 / 11، 64 بت - موصى به |
| **MiniEdit-32bit.exe** | الحواسيب القديمة، 32 بت، ويعمل ايضا على 64 بت |

> من دون نافذة سوداء. من دون تثبيت. المحرر فقط.

### المميزات

- **ملف:** جديد، فتح، حفظ، حفظ باسم
- **ارقام الاسطر** - متزامنة مع التمرير
- **بحث** - مربع بحث وزر بحث
- **الوضع الليلي والوضع النهاري**، التفاف النص
- **شريط الحالة:** السطر والعمود
- **قائمة الزر الايمن:** نسخ، لصق، تحديد الكل، تنسيق الكود، الترميز UTF-8 / ASCII
- **تنسيق الكود** - تحويل الجدولة الى 4 مسافات، اصلاح المسافات البادئة
- **ازاحة تلقائية** - Enter بعد القوس او النقطتين يضيف ازاحة تلقائيا
- **تنسيق تلقائي عند اللصق** - الصق كودا غير منظم، يصبح منظما
- **مستقر** - مبني على تحكم Win32 EDIT، من دون اعطال

### كيفية الاستعمال

1. حمل MiniEdit-64bit.exe من Releases
2. نقرة مزدوجة
3. اكتب، ثم ملف - حفظ

### كيفية البناء

المتطلبات: راست و cargo-zigbuild

    cargo zigbuild --release --target x86_64-pc-windows-gnu
    cargo zigbuild --release --target i686-pc-windows-gnu

ملف EXE يوجد في target / release / GM.exe - ملف واحد، حوالي 900 كيلوبايت، يعمل على اي حاسوب ويندوز.

### لماذا ميني ايديت؟

| المحررات الاخرى | ميني ايديت |
| :--- | :--- |
| 200 ميغابايت او اكثر | **حوالي 900 كيلوبايت** |
| تحتاج تثبيتا | **من دون تثبيت** |
| تحتاج ذاكرة ومعالجا قويا | **يعمل بذاكرة 1 غيغابايت** |
| ثقيل على الحاسوب القديم | **سريع على الحاسوب القديم** |

---

**المستودع:** https://github.com/khalidaitSahall/MiniEdit
**الترخيص:** مجاني للاستعمال والتعديل والمشاركة.
**صمم للحواسيب الضعيفة، من طرف شخص يستعمل حاسوبا ضعيفا.**
