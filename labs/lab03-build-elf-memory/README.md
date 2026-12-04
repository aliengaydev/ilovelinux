# Lab 3. Побудова програми, ELF та організація пам'яті

**Студент:** Чернявський О.І., група КН-24  
**Середовище:** Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, binutils 2.42

Файли `*.i`, `*.s`, `*.o` та виконувані файли не комітяться — їх можна відтворити командами нижче.

---

## Базова програма (`program.c`)

```
$ gcc -Wall -Wextra program.c -o program && ./program
Result: 30
```

## Завдання 1. Preprocessing

```
$ gcc -E program.c -o program.i
$ file program.i
program.i: C source, ASCII text
$ wc -l program.c program.i
   16 program.c
  829 program.i
$ grep -n "int main" program.i
824:int main(void)
$ grep -n "printf" program.i
476:extern int printf (const char *__restrict __format, ...);
```

- **Чому `program.i` більший?** Препроцесор підставив замість `#include <stdio.h>` увесь вміст `stdio.h` та всіх заголовків, які він сам підключає (`features.h`, `bits/types.h`, …). 16 рядків перетворилися на 829, а наш код — лише останні рядки.
- **Що сталося з `#include <stdio.h>`?** Директиву замінено текстом заголовка: оголошеннями типів і функцій, зокрема `extern int printf(...)`. Рядки на кшталт `# 1 "/usr/include/stdio.h"` — маркери, щоб компілятор знав, з якого файлу прийшов код.
- **Чи є `program.i` машинним кодом?** Ні, це досі текст мовою C (`file` каже «C source»).
- **Чи може CPU його виконати?** Ні.

## Завдання 2. Compilation

```
$ gcc -S -O0 -masm=intel program.i -o program.s
$ file program.s
program.s: assembler source, ASCII text
```

- **Мова:** Assembly x86-64 (Intel syntax), текстовий файл.
- **Machine code?** Ні, це ще текст.
- **ISA:** x86-64.
- **`main` і `add`:** так, є мітки `add:` і `main:`, а `return a + b;` перетворився на `mov edx, …` / `mov eax, …` / `add eax, edx`.

## Завдання 3. Assembly → Object file

```
$ gcc -c program.s -o program.o
$ file program.o
program.o: ELF 64-bit LSB relocatable, x86-64, version 1 (SYSV), not stripped
```

`cat program.o` виводить нечитабельні символи, бо це двійковий файл. Перші байти — сигнатура ELF: `0x7F 'E' 'L' 'F'`.

### Machine code в object file

```
$ objdump -d -M intel program.o
0000000000000000 <add>:
   0:  f3 0f 1e fa      endbr64
   4:  55               push   rbp
   ...
  14:  01 d0            add    eax,edx
  16:  5d               pop    rbp
  17:  c3               ret

0000000000000018 <main>:
  ...
  24:  8b 05 00 00 00 00   mov    eax,DWORD PTR [rip+0x0]   ; global_value
  2a:  be 14 00 00 00      mov    esi,0x14
  2f:  89 c7               mov    edi,eax
  31:  e8 00 00 00 00      call   36 <main+0x1e>            ; add
  ...
  4d:  e8 00 00 00 00      call   52 <main+0x3a>            ; printf
```

Важливе спостереження: в object file адреси ще не відомі. Код починається з адреси `0`, а в інструкціях `call` і `mov` на місці адрес стоять нулі `00 00 00 00`. `objdump -dr` показує, що це **relocations**, які має заповнити linker:

```
26: R_X86_64_PC32   global_value-0x4
32: R_X86_64_PLT32  add-0x4
41: R_X86_64_PC32   .rodata-0x4
4e: R_X86_64_PLT32  printf-0x4
```

| File | Representation |
|---|---|
| `program.c` | вихідний код C (текст) |
| `program.i` | C після препроцесора: заголовки підставлені, макроси розгорнуті (текст) |
| `program.s` | Assembly x86-64 (текст) |
| `program.o` | двійковий ELF relocatable object: machine code + таблиця символів + relocations |

## Завдання 4. Symbols

```
$ nm program.o
0000000000000000 T add
0000000000000000 B global_empty
0000000000000000 D global_value
0000000000000018 T main
                 U printf
```

`T` — визначено в `.text`, `D` — у `.data`, `B` — у `.bss`, `U` — undefined (використовується, але визначено деінде).

- **Реалізація `add()` є?** Так (`T`).
- **Реалізація `main()` є?** Так (`T`).
- **Реалізація `printf()` є?** Ні — `U`, лише посилання.
- **Як тоді працює `printf()`?** Linker зв'язує посилання з бібліотекою C (`libc.so.6`), а під час запуску динамічний завантажувач підставляє реальну адресу.

## Завдання 5. Linking

```
$ gcc program.o -o program
$ file program
program: ELF 64-bit LSB pie executable, x86-64, version 1 (SYSV), dynamically linked,
         interpreter /lib64/ld-linux-x86-64.so.2, ..., for GNU/Linux 3.2.0, not stripped
$ ./program
Result: 30
```

`program.o` — це **relocatable**, а `program` — **pie executable**, у якого є interpreter (динамічний завантажувач) і вирішені адреси.

## Завдання 6. Linker error та її виправлення

```
$ gcc -c main.c -o main.o        # успішно
$ gcc main.o -o app
/usr/bin/ld: main.o: in function `main':
main.c:(.text+0x17): undefined reference to `calculate'
collect2: error: ld returned 1 exit status
```

**Чому компіляція пройшла, а лінкування — ні?** Компілятору достатньо оголошення `int calculate(int a, int b);`: він знає типи і може згенерувати `call` з порожньою relocation. Перевірити, що функція **існує**, може лише linker, коли збирає всі object files разом, а визначення `calculate` ніде немає.

Виправлення:

```
$ gcc -c calculate.c -o calculate.o
$ nm main.o
                 U calculate
0000000000000000 T main
                 U printf
$ nm calculate.o
0000000000000000 T calculate
$ gcc main.o calculate.o -o app && ./app
30
```

`main.o` потребує `calculate` (`U`), а `calculate.o` її визначає (`T`). Linker зіставив символ і заповнив адресу.

## Завдання 7. ELF header

```
$ readelf -h program
  Class:                             ELF64
  Data:                              2's complement, little endian
  Type:                              DYN (Position-Independent Executable file)
  Machine:                           Advanced Micro Devices X86-64
  Entry point address:               0x1060
```

| ELF property | Значення |
|---|---|
| Class | ELF64 |
| Data | 2's complement, little endian |
| Type | DYN (Position-Independent Executable file) |
| Machine | Advanced Micro Devices X86-64 |
| Entry point | 0x1060 |

`ELF64` — 64-бітний формат ELF (64-бітні адреси та зміщення). `Machine` показує архітектуру x86-64 (AMD64). `Data: little endian` збігається з результатом Lab 1. Entry point `0x1060` — це не `main` (`0x1161`), а `_start` (`nm program` → `0000000000001060 T _start`): спочатку виконується код запуску C runtime, і вже він викликає `main`.

## Завдання 8. ELF sections

```
$ readelf -S -W program
  [16] .text    PROGBITS  0000000000001060 001060 000142 00  AX ...
  [18] .rodata  PROGBITS  0000000000002000 002000 000010 00   A ...
  [25] .data    PROGBITS  0000000000004000 003000 000014 00  WA ...
  [26] .bss     NOBITS    0000000000004014 003014 00000c 00  WA ...
```

| Section | Що містить (у нашій програмі) |
|---|---|
| `.text` | машинний код `_start`, `add`, `main` (прапорці `AX` — alloc + execute) |
| `.rodata` | константні дані тільки для читання: рядок формату `"Result: %d\n"` (прапорець `A`, без `W`) |
| `.data` | ініціалізовані глобальні змінні: `global_value = 10` за адресою `0x4010` (`nm` → `D`) |
| `.bss` | неініціалізовані (нульові) глобальні: `global_empty` за адресою `0x4018` (`nm` → `B`) |

`.bss` має тип `NOBITS` — у файлі для неї немає байтів, лише записаний розмір.

## Завдання 9. `.data` та `.bss` (`sections.c`)

```
$ ./sections
123 0 456 0 Computer Systems
$ nm sections
0000000000004010 D initialized
0000000000002010 R message
0000000000004014 d static_initialized
0000000000004020 b static_uninitialized
000000000000401c B uninitialized
$ objdump -s -j .data sections
 4010 7b000000 c8010000                    {.......
$ objdump -s -j .rodata sections
 2010 436f6d70 75746572 20537973 74656d73  Computer Systems
```

| Змінна | Секція | Доказ |
|---|---|---|
| `initialized = 123` | `.data` | `D`, у `.data` за `0x4010` лежить `7b000000` = 123 (little-endian) |
| `uninitialized` | `.bss` | `B` за `0x401c` (у діапазоні `.bss` `0x4018…0x4028`) |
| `static_initialized = 456` | `.data` | `d` за `0x4014`, байти `c8010000` = 0x1C8 = 456 |
| `static_uninitialized` | `.bss` | `b` за `0x4020` |
| `message` | `.rodata` | `R` за `0x2010`, байти `436f6d70…` = «Computer Systems» |

Мала літера в `nm` (`d`, `b`) означає локальний символ — `static` робить змінну невидимою для інших object files.

## Завдання 10. Розмір областей і великий `.bss`

Для експерименту `sections.c` має варіант з `-DLARGE_BSS`, де `int uninitialized;` замінено на `int large_array[100000];`.

```
$ size sections
   text    data     bss     dec     hex filename
   1450     608      16    2074     81a sections
$ ls -l sections        -> 16144 bytes

$ gcc -Wall -Wextra -DLARGE_BSS sections.c -o sections_big
$ size sections_big
   text    data     bss     dec     hex filename
   1450     608  400040  402098   622b2 sections_big
$ ls -l sections_big    -> 16152 bytes
```

`text` і `data` не змінилися, `bss` зріс із 16 до 400 040 байтів (+400 000 = 100 000 × 4), а файл виріс лише на **8 байтів**.

**Чому так?** `.bss` містить лише нулі, тому зберігати їх у файлі немає сенсу. В ELF записано лише розмір секції (`NOBITS`). Під час запуску завантажувач виділяє потрібну кількість пам'яті й заповнює її нулями. Тобто `.bss` займає місце в пам'яті процесу, але не на диску. Якби масив був ініціалізований ненульовими значеннями, він потрапив би в `.data`, і файл виріс би на ~400 KB.

## Завдання 11. Dynamic libraries

```
$ ldd program
    linux-vdso.so.1 (0x00007f17e4017000)
    libc.so.6 => /lib/x86_64-linux-gnu/libc.so.6 (0x00007f17e3c00000)
    /lib64/ld-linux-x86-64.so.2 (0x00007f17e4019000)
$ nm program | grep printf
                 U printf@GLIBC_2.2.5
```

- **Чи є повна реалізація `printf()` у нашому executable?** Ні: у `program` (16 KB) `printf` досі `U`. Код знаходиться в `libc.so.6`.
- **`.so`** — shared object, динамічна (спільна) бібліотека.
- **Чому кілька програм можуть використовувати одну бібліотеку?** Її код у пам'яті лише для читання, тому ОС відображає ті самі фізичні сторінки `libc` у адресний простір багатьох процесів.
- **Перевага:** менші виконувані файли, менше використання RAM і оновлення бібліотеки (наприклад, виправлення безпеки) без перекомпіляції всіх програм.

## Завдання 12. Executable та process

```
$ ./process
PID: 577
Process is running...

$ ps -o pid,ppid,stat,cmd -p 577      # у другому терміналі
  PID  PPID STAT CMD
  577   570 S    ./process
$ readlink /proc/577/exe
/workspaces/computer-systems-course/labs/lab03-build-elf-memory/process
```

`process` — файл на диску: незмінні байти ELF, які можуть лежати роками без виконання. PID 577 — **запущений екземпляр** цієї програми: він має власний адресний простір, стек, heap, стан (`S` — sleeping, бо виконується `sleep(60)`) і батьківський процес (PPID 570 — shell, з якого його запущено). Після завершення процес зникає, а файл лишається.

## Завдання 13. Де знаходяться дані

**Прогноз:**

| Об'єкт | Очікувана область |
|---|---|
| `main` | code |
| `global_initialized` | data |
| `global_uninitialized` | bss |
| `static_initialized` | data |
| `static_uninitialized` | bss |
| `local` | stack |
| dynamic allocation | heap |

**Результат (3 запуски):**

| Об'єкт | Run 1 | Run 2 | Run 3 |
|---|---|---|---|
| main | `0x557c4b1841a9` | `0x56273c19f1a9` | `0x55debc54b1a9` |
| global initialized | `0x557c4b187010` | `0x56273c1a2010` | `0x55debc54e010` |
| global uninitialized | `0x557c4b18701c` | `0x56273c1a201c` | `0x55debc54e01c` |
| static initialized | `0x557c4b187014` | `0x56273c1a2014` | `0x55debc54e014` |
| static uninitialized | `0x557c4b187020` | `0x56273c1a2020` | `0x55debc54e020` |
| local | `0x7ffc1adc107c` | `0x7ffd48a488fc` | `0x7ffe4fcd5cec` |
| dynamic | `0x557c6c7692a0` | `0x56275d9422a0` | `0x55def48512a0` |

Прогноз підтвердився. Молодші цифри адрес збігаються зі зміщеннями з `nm`: `main` закінчується на `…1a9`, `.data` — на `…010` і `…014`, `.bss` — на `…01c` і `…020`.

- **Які адреси поруч?** `main` і всі глобальні/статичні змінні (`0x55…`), різниця лише ~0x3000: це один образ executable.
- **`global_initialized` і `global_uninitialized` поруч?** Так, `.data` і `.bss` ідуть одна за одною (`…010` і `…01c`).
- **`local` поруч з глобальними?** Ні, стек дуже далеко, у верхній частині адресного простору (`0x7ffc…`).
- **`malloc` поруч з `local`?** Ні, heap (`0x557c6c…`) розташований трохи вище за образ програми, а стек — значно вище.
- **Висновок:** адресний простір процесу складається з окремих областей: образ програми (code + data + bss), heap над ним і stack на верхніх адресах.

## Завдання 14. Адреси між запусками

Адреси **різні** при кожному запуску (див. таблицю вище) — це ASLR (`/proc/sys/kernel/randomize_va_space = 2`). Проте зміщення всередині образу (`…1a9`, `…010`, `…01c`) не змінюються: ОС зсуває всю програму як єдине ціле на випадкову базову адресу. Це можливо, бо executable є PIE (Position-Independent).

## Завдання 15. Stack

```
$ ./stack
level1: &a = 0x7fff36c26e24
level2: &b = 0x7fff36c26e04
level3: &c = 0x7fff36c26de4
```

- **Чи змінюються адреси?** Так, кожен вкладений виклик має свій кадр стеку.
- **Напрямок:** кожна наступна адреса **менша** на `0x20` (32 байти): стек росте вниз.
- **Чи узгоджується з x86-64?** Так, на x86-64 `call`/`push` зменшують `rsp`, тобто стек росте в бік менших адрес.

## Завдання 16. Heap

**Прогноз:** адреси будуть близько, але не обов'язково суміжні.

```
$ ./heap
a: 0x5620cbdc42a0
b: 0x5620cbdc42c0
c: 0x5620cbdc42e0
```

Тут адреси йдуть по зростанню з кроком `0x20` (32 байти), хоча запитано лише 4 байти: allocator glibc додає службовий заголовок і вирівнює блоки. Це поведінка конкретного allocator на «свіжому» heap, а не гарантія. Головне, що всі три блоки лежать у heap (`0x5620…`), далеко від стеку (`0x7fff…`).

---

## Фінальне завдання (`memory_map.c`)

```
$ ./memory_map
Code/function:        0x556266bd31c9
String literal:       0x556266bd4004
Global initialized:   0x556266bd6010
Static initialized:   0x556266bd6014
Global uninitialized: 0x556266bd601c
Static uninitialized: 0x556266bd6020
Heap allocation:      0x55627c4e12a0
Stack/local:          0x7ffe36961264
```

Базова адреса образу: `0x556266bd31c9 − 0x11c9 (square з nm) = 0x556266bd2000`. Тоді літерал лежить за зміщенням `0x2004` (`.rodata` 0x2000…), змінні — `0x4010…0x4020` (`.data` 0x4000, `.bss` 0x4018), як показують `readelf -S` і `nm`.

### Карта пам'яті моєї програми

```
Higher addresses
┌──────────────────────────────────────────────┐
│ Stack                    0x7ffe36961264       │
│   local (int, результат square(7))            │
├──────────────────────────────────────────────┤
│              ...  (велика порожнеча)          │
├──────────────────────────────────────────────┤
│ Heap                     0x55627c4e12a0       │
│   heap_value = malloc(sizeof(int))            │
├──────────────────────────────────────────────┤
│ .bss                     0x556266bd601c       │
│   global_uninitialized   …601c                │
│   static_uninitialized   …6020                │
├──────────────────────────────────────────────┤
│ .data                    0x556266bd6010       │
│   global_initialized     …6010  (= 2026)      │
│   static_initialized     …6014  (= 24)        │
├──────────────────────────────────────────────┤
│ .rodata                  0x556266bd4004       │
│   "KROK Computer Systems"                     │
├──────────────────────────────────────────────┤
│ .text                    0x556266bd31c9       │
│   square(), main()                            │
└──────────────────────────────────────────────┘
Lower addresses
```

### Фінальний аналіз build pipeline

```
gcc -E memory_map.c -o memory_map.i
gcc -S -O0 -masm=intel memory_map.i -o memory_map.s
gcc -c memory_map.s -o memory_map.o
gcc memory_map.o -o memory_map
```

```
memory_map.c: C source, ASCII text
memory_map.i: C source, ASCII text
memory_map.s: assembler source, ASCII text
memory_map.o: ELF 64-bit LSB relocatable, x86-64, version 1 (SYSV), not stripped
memory_map:   ELF 64-bit LSB pie executable, x86-64, ..., dynamically linked, ...
```

| Файл | Етап | Що містить | Чи може CPU виконати безпосередньо? |
|---|---|---|---|
| `.c` | вихідний код | текст C, написаний програмістом | Ні |
| `.i` | після препроцесора (`gcc -E`) | текст C з підставленими заголовками й розгорнутими макросами | Ні |
| `.s` | після компілятора (`gcc -S`) | текст Assembly x86-64 | Ні |
| `.o` | після асемблера (`gcc -c`) | ELF relocatable: machine code, символи, relocations з невирішеними адресами | Ні: адреси не заповнені, немає entry point і бібліотек |
| executable | після linker (`gcc`) | ELF executable: зв'язаний machine code, секції, entry point, залежності від `.so` | Так, після завантаження ОС у процес |

---

## Контрольні питання

1. **Етапи:** preprocessing → compilation → assembly → linking (далі завантаження ОС).
2. **Препроцесор** обробляє `#include`, `#define`, `#ifdef`: вставляє файли, розгортає макроси, прибирає коментарі.
3. **Компілятор** перекладає C (`.i`) в Assembly (`.s`).
4. **Асемблер** кодує Assembly у machine code і створює object file (`.o`).
5. **Object file** містить machine code і дані окремого модуля, таблицю символів і relocations.
6. **Linker** об'єднує object files і бібліотеки, зіставляє символи, призначає адреси й заповнює relocations.
7. **`undefined reference`** — linker знайшов використання символу, але ніде не знайшов його визначення.
8. **Symbol** — ім'я функції або глобальної змінної, пов'язане з адресою в object file.
9. **Header vs library:** header (`.h`) — текст з оголошеннями для компілятора; library (`.so`, `.a`) — скомпільований machine code з реалізаціями для linker/завантажувача.
10. **ELF** (Executable and Linkable Format) — формат object files, executable та shared libraries у Linux.
11. **`.text`** — машинний код.
12. **`.rodata`** — константи тільки для читання (рядкові літерали, `const`-масиви).
13. **`.data` vs `.bss`:** `.data` — ініціалізовані ненульовими значеннями глобальні/статичні змінні (значення зберігаються у файлі); `.bss` — неініціалізовані/нульові (у файлі лише розмір).
14. **Чому велика `.bss` не збільшує файл?** Нулі не зберігаються, їх створює завантажувач у пам'яті.
15. **`ldd`** показує динамічні бібліотеки, від яких залежить програма, і де вони знайдені.
16. **Executable vs process:** executable — файл на диску, process — запущений екземпляр із PID, пам'яттю і станом.
17. **Local variables** — у стеку, у кадрі функції.
18. **Heap** — для динамічної пам'яті (`malloc`/`free`), розмір і час життя якої визначає програма.
19. **Stack vs heap:** стек керується автоматично викликами функцій (LIFO, дуже швидкий, обмежений розмір), а heap — вручну програмістом, довільний час життя.
20. **Чому адреси змінюються?** ASLR випадково розміщує області процесу, щоб ускладнити атаки.
21. **Temporal locality** — до даних, використаних нещодавно, найімовірніше звернуться знову (змінна циклу, лічильник).
22. **Spatial locality** — після звернення до адреси ймовірно звернуться до сусідніх (послідовний обхід масиву, наступні інструкції в `.text`). Саме на цих властивостях працює кеш.

## Висновок

Команда `gcc program.c -o program` насправді виконує 4 етапи: препроцесор розгортає заголовки (16 → 829 рядків), компілятор створює Assembly, асемблер — relocatable ELF із «дірками» замість адрес, а linker заповнює ці адреси й зв'язує програму з `libc.so.6`. Помилка `undefined reference` виникає саме на останньому етапі. В executable код лежить у `.text`, константи в `.rodata`, ініціалізовані змінні в `.data`, нульові в `.bss`, причому `.bss` займає місце лише в пам'яті, а не у файлі (+400 000 байтів bss → +8 байтів файлу). Під час виконання процес має окремі області: образ програми, heap і stack, що росте вниз, а ASLR щоразу зсуває їхні адреси.
