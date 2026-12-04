# Lab 6. Віртуальна пам'ять, File Descriptors та I/O

**Студент:** Чернявський О.І., група КН-24  
**Середовище:** Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, strace

Компіляція: `gcc -Wall -Wextra file.c -o file`, без попереджень.

Додаткові режими (щоб не дублювати файли):

- `./page_size ADDR` — розкладає hex-адресу на номер сторінки та зміщення;
- `./file_offset seek` — `lseek()` між двома `read()`;
- `./buffering flush` — `fflush(stdout)` перед `write()`.

Згенеровані файли (`example.txt`, `output.txt`, `input.txt`, `normal.txt`, `destination.txt` тощо) не комітяться.

---

# Частина I. Virtual Memory

## Завдання 1. Де знаходяться дані (`memory_layout.c`)

| Об'єкт | Run 1 | Run 2 | Run 3 |
|---|---|---|---|
| function | `0x5639834a21c9` | `0x5650105ba1c9` | `0x5600350501c9` |
| initialized global | `0x5639834a5010` | `0x5650105bd010` | `0x560035053010` |
| uninitialized global | `0x5639834a501c` | `0x5650105bd01c` | `0x56003505301c` |
| static | `0x5639834a5014` | `0x5650105bd014` | `0x560035053014` |
| heap allocation | `0x5639a9d332a0` | `0x56501c6402a0` | `0x5600625082a0` |
| local variable | `0x7ffd9a2b71dc` | `0x7ffdc3a2ff2c` | `0x7ffcaa79efac` |

- **Що поруч?** Функція й усі глобальні/статичні змінні лежать в одній області (різниця ~`0x2e00`), бо це один образ executable.
- **Heap схожий на глобальні?** Так, теж `0x56…`, трохи вище за образ програми (на кілька сотень МБ, випадкова відстань).
- **Stack в іншій області?** Так, у самому верху адресного простору користувача (`0x7ffd…`).
- **Однакові між запусками?** Ні, через ASLR усі бази щоразу інші. Проте зміщення всередині образу (`…1c9`, `…010`, `…014`, `…01c`) не змінюються.

Ці числа — **віртуальні адреси** в адресному просторі процесу, а не фізичні адреси RAM.

## Завдання 2–3. Memory map (`memory_maps.c` + `/proc/PID/maps`)

```
PID: 1501
main: 0x56461bf6b229
global: 0x56461bf6e010
heap: 0x56463a7652a0
stack: 0x7fff6154ccec
```

`cat /proc/1501/maps` (шлях до файла скорочено до `./`):

```
56461bf6a000-56461bf6b000 r--p 00000000 fe:00 811561   ./memory_maps   <- ELF header, .rodata тощо
56461bf6b000-56461bf6c000 r-xp 00001000 fe:00 811561   ./memory_maps   <- .text (код)
56461bf6c000-56461bf6d000 r--p 00002000 fe:00 811561   ./memory_maps
56461bf6d000-56461bf6e000 r--p 00002000 fe:00 811561   ./memory_maps   <- RELRO (read-only після релокацій)
56461bf6e000-56461bf6f000 rw-p 00003000 fe:00 811561   ./memory_maps   <- .data / .bss
56463a765000-56463a786000 rw-p 00000000 00:00 0        [heap]
7f5659e00000-7f5659e28000 r--p 00000000 fe:00 44       /usr/lib/x86_64-linux-gnu/libc.so.6
7f5659e28000-7f5659fb1000 r-xp 00028000 fe:00 44       /usr/lib/x86_64-linux-gnu/libc.so.6
7f5659fb1000-7f565a000000 r--p 001b1000 fe:00 44       /usr/lib/x86_64-linux-gnu/libc.so.6
7f565a000000-7f565a004000 r--p 001ff000 fe:00 44       /usr/lib/x86_64-linux-gnu/libc.so.6
7f565a004000-7f565a006000 rw-p 00203000 fe:00 44       /usr/lib/x86_64-linux-gnu/libc.so.6
...
7f565a069000-7f565a06b000 r-xp 00000000 00:00 0        [vdso]
7f565a06b000-7f565a06c000 r--p 00000000 fe:00 42       /usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2
...
7fff6152e000-7fff61553000 rw-p 00000000 00:00 0        [stack]
```

Зіставлення адрес із mappings:

| Адреса з програми | Mapping | Права |
|---|---|---|
| `main` `0x56461bf6b229` | `56461bf6b000-56461bf6c000` (executable) | `r-xp` |
| `global` `0x56461bf6e010` | `56461bf6e000-56461bf6f000` (executable) | `rw-p` |
| `heap` `0x56463a7652a0` | `56463a765000-56463a786000 [heap]` | `rw-p` |
| `stack` `0x7fff6154ccec` | `7fff6152e000-7fff61553000 [stack]` | `rw-p` |

Кожна адреса лежить усередині відповідного діапазону `start ≤ addr < end`. Shared libraries (`libc.so.6`, `ld-linux`) відображені окремо в області `0x7f56…`.

## Memory permissions

- `r-xp` для коду: читати й виконувати, але **не писати**. Якщо програма (або атакуючий через помилку переповнення) спробує змінити свій код, MMU згенерує fault.
- `rw-p` для даних, heap і stack: читати й писати, але **не виконувати** (NX). Навіть якщо в буфер записати машинний код, CPU відмовиться його виконати.

Це **memory protection** (принцип W^X — writable XOR executable): кожна сторінка має лише ті права, які їй потрібні, і апаратура (MMU) перевіряє їх при кожному доступі.

## Завдання 4. Page size (`page_size.c`)

```
$ getconf PAGE_SIZE
4096
$ ./page_size
Page size: 4096 bytes
```

Фактичний розмір сторінки — **4096 байтів** (4 KiB). Усі межі в `/proc/PID/maps` кратні 0x1000 = 4096.

### Page number та offset

Візьмемо `global initialized` з Run 1: `0x5639834a5010`.

```
$ ./page_size 5639834a5010
Address:     0x5639834a5010
Page number: 0x5639834a5
Offset:      0x10 (16)
```

```
Virtual Address  0x5639834a5010
│
├── Virtual Page Number = 0x5639834a5010 / 4096 = 0x5639834a5
│
└── Offset              = 0x5639834a5010 % 4096 = 0x010 (16)
```

Оскільки 4096 = 2¹², offset — це просто молодші 12 бітів (3 hex-цифри), а номер сторінки — решта. Для `stack` `0x7ffd9a2b71dc`: VPN = `0x7ffd9a2b7`, offset = `0x1dc` (476). Номер сторінки перекладається через page table у фізичний frame, а offset лишається тим самим.

## Завдання 5. Heap і virtual memory (`heap_growth.c`)

```
PID: 1517
Allocated 104857600 bytes
Address: 0x7f3f0edff010
```

| Момент | VmSize | VmRSS |
|---|---|---|
| одразу після `malloc(100 MB)` | 105 112 kB | 1 736 kB |
| після запису по одному байту в кожну сторінку | 105 112 kB | 104 132 kB |

- `VmSize` (розмір віртуального адресного простору) зріс на 100 MB **одразу** після `malloc`, а `VmRSS` (фізична RAM, яку реально займає процес) лишився ~1.7 MB.
- Лише коли програма **записала** в кожну сторінку, ОС через page fault виділила фізичні frames — RSS виріс на ~100 MB, а VmSize не змінився.

Отже, `malloc(100 MB)` лише зарезервував віртуальні адреси, а фізична пам'ять видається ліниво, по сторінці, при першому доступі (demand paging).

Додаткове спостереження: адреса `0x7f3f0edff010` лежить **не** в `[heap]`, а в окремому анонімному mapping `7f3f0edff000-7f3f15200000 rw-p`. Великі блоки (від 128 KB за замовчуванням) glibc виділяє через `mmap`, а не розширює `[heap]` через `brk`.

## Завдання 6. Invalid memory access (`invalid_memory.c`)

```
$ ./invalid_memory
About to access invalid memory
Segmentation fault                    # bash: exit code 139 = 128 + 11 (SIGSEGV)
```

```
$ strace ./invalid_memory
...
write(1, "About to access invalid memory\n", 31) = 31
--- SIGSEGV {si_signo=SIGSEGV, si_code=SEGV_MAPERR, si_addr=NULL} ---
+++ killed by SIGSEGV +++
```

```
Process ── запис за адресою 0 ──► MMU: сторінка 0 не відображена
                                    │
                                    ▼
                               page fault ──► Kernel: адреса невалідна (SEGV_MAPERR)
                                                │
                                                ▼
                                    процесу надіслано SIGSEGV → завершення
```

- **Чому не можна писати за адресою 0?** Сторінка 0 навмисно не відображена в адресному просторі жодного процесу, щоб розіменування `NULL` (поширена помилка) одразу ловилося, а не тихо псувало дані.
- **Як це захищає систему?** Процес може звертатися лише до своїх відображених сторінок з дозволеними правами. Некоректний доступ зупиняється апаратно і не потрапляє в пам'ять інших процесів чи ядра.
- **Чи RAM зламана?** Ні. `Segmentation fault` означає логічну помилку програми: звернення до віртуальної адреси, якої немає в її адресному просторі. `si_addr=NULL` точно показує, куди був доступ.

# Частина II. File Descriptors та I/O

## Завдання 7. Standard fds (`standard_fds.c`)

```
STDIN = 0
STDOUT = 1
STDERR = 2
```

## Завдання 8. Fds процесу (`fd_observer.c`)

Запуск у терміналі:

```
$ ls -l /proc/1561/fd
0 -> /dev/pts/0
1 -> /dev/pts/0
2 -> /dev/pts/0
```

Усі три стандартні дескриптори вказують на **псевдотермінал** `/dev/pts/0`, а не на фізичний пристрій: термінал VS Code в Codespace — це програмна емуляція (pty). Для порівняння, якщо запустити з перенаправленням (`./fd_observer > out.txt 2> err.txt < /dev/null`):

```
0 -> /dev/null
1 -> /tmp/fo.txt
2 -> /tmp/fe.txt
```

Програма та сама, змінилося лише те, на що вказують дескриптори 0/1/2.

## Завдання 9. Відкриваємо файл (`open_file.c`)

```
$ ./open_file
Opened file descriptor: 3

$ ls -l /proc/PID/fd
0 -> /dev/pts/1
1 -> /dev/pts/1
2 -> /dev/pts/1
3 -> /workspaces/computer-systems-course/labs/lab06-memory-io/example.txt
```

**Чому fd 3?** 0, 1, 2 уже зайняті, а ядро завжди видає **найменший вільний** номер. Але програма не має покладатися на число 3 (якщо, наприклад, закрити stdin, наступний `open()` поверне 0).

### Pathname vs file descriptor

`"example.txt"` — це **ім'я** у файловій системі: рядок, який треба розібрати по каталогах і перевірити права. `open()` робить це один раз і повертає **fd 3** — невелике ціле число, індекс у таблиці відкритих файлів процесу в ядрі. Цей запис уже містить посилання на файл, режим доступу (`O_WRONLY`) і поточний offset. Далі `read()`/`write()` працюють лише з числом 3, без повторного пошуку шляху.

## Завдання 10. `write()` (`write_file.c`)

```
$ ./write_file
Requested: 19 bytes
Written: 19 bytes
$ cat output.txt
Hello from write()
```

- **Де `message`?** Локальний масив у стеку `main`, тобто у віртуальній пам'яті процесу.
- **`fd`** — дескриптор `output.txt`, отриманий з `open()`.
- **`size`** — скільки байтів передати (19).
- **Що повертає `write()`?** Кількість реально записаних байтів (19) або −1 при помилці. Успішний `write()` може записати **менше** запитаного (partial write) — тому правильна програма має це перевіряти.

## Завдання 11. `read()` (`read_file.c`)

```
$ ./read_file
Computer Systems
Operating Systems
```

`read()` повертає `> 0` — кількість прочитаних байтів, `0` — кінець файла (EOF), `−1` — помилку. Тому цикл `while ((n = read(...)) > 0)` читає блоками по 16 байтів, доки не отримає 0.

## Завдання 12. File offset (`file_offset.c`)

**Прогноз:** другий `read()` **не** прочитає ті самі байти, бо offset зсунеться на 5.

```
$ ./file_offset
First:  [Compu]  offset now = 5
Second: [ter S]  offset now = 10
```

Прогноз підтвердився. Ядро для кожного відкритого файла зберігає поточну позицію: після першого `read(…, 5)` вона стала 5, і другий `read` продовжив з неї.

З `lseek()`:

```
$ ./file_offset seek
First:  [Compu]  offset now = 5
lseek(fd, 0, SEEK_SET) -> offset = 0
Second: [Compu]  offset now = 5
```

Після `lseek(fd, 0, SEEK_SET)` offset повернувся на початок, і другий `read` прочитав ті самі 5 байтів.

**Sequential vs random access:** послідовний доступ — читати байт за байтом від початку, а offset рухається автоматично (`read` за `read`). Довільний доступ — одразу перейти до будь-якої позиції через `lseek` і читати звідти, не читаючи все попереднє.

## Завдання 13. I/O через `strace`

```
$ strace -e trace=openat,read,write,close ./read_file
openat(AT_FDCWD, "/etc/ld.so.cache", O_RDONLY|O_CLOEXEC) = 3     <- завантажувач шукає libc
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libc.so.6", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\3\0\0\0..."..., 832) = 832
close(3)                                = 0
openat(AT_FDCWD, "input.txt", O_RDONLY) = 3                     <- open("input.txt")
read(3, "Computer Systems", 16)         = 16
write(1, "Computer Systems", 16)        = 16
read(3, "\nOperating Syste", 16)        = 16
write(1, "\nOperating Syste", 16)       = 16
read(3, "ms\n", 16)                     = 3                     <- залишок
write(1, "ms\n", 3)                     = 3
read(3, "", 16)                         = 0                     <- EOF
close(3)                                = 0
```

Перші рядки — це динамічний завантажувач, що відкриває `libc.so.6` до виконання нашого `main`. Далі видно цикл з коду: `open → read 16 → write 16 → … → read = 0 (EOF) → close`.

## Завдання 14. `stdout` та `stderr` (`streams.c`)

```
$ ./streams
Normal output
Error output

$ ./streams > normal.txt
Error output                <- на екрані лишився тільки stderr
$ cat normal.txt
Normal output
```

`>` перенаправив лише fd 1: normal output потрапив у файл, а error output, що йде через fd 2, залишився на терміналі. Програма все ще робить `write(1, …)`, але shell перед `exec` через `dup2()` змінив, на що вказує дескриптор 1. Тому програмі не потрібен окремий код для запису у файл.

## Завдання 15–16. `printf()` vs `write()` та `fflush()` (`buffering.c`)

Без `fflush` (у терміналі):

```
$ ./buffering
DABC
$ strace -e write ./buffering
write(1, "D", 1)                        = 1
write(1, "ABC", 3)                      = 3
```

Три `printf` дали **один** `write(1, "ABC", 3)`, і він стався **після** `write("D")`, тож на екрані `DABC`, хоча в коді порядок A, B, C, D. `printf` складав символи в буфер stdio, а буфер був скинутий лише при `exit()`. У терміналі stdout line-buffered, але рядок без `\n` теж чекає.

З `fflush(stdout)` (`./buffering flush`):

```
$ ./buffering flush
ABCD
$ strace -e write ./buffering flush
write(1, "ABC", 3)                      = 3
write(1, "D", 1)                        = 1
```

`fflush(stdout)` примусово віддає вміст буфера stdio в ядро (`write`) саме в цій точці, тому порядок виводу збігся з порядком у програмі. Program order ≠ порядок зовнішнього I/O, якщо змішувати шари з різною буферизацією.

---

## Фінальне завдання — `file_copy.c`

Програма копіює файл лише через `open()` / `read()` / `write()` / `close()` з буфером 4096 байтів.

Особливості реалізації:

- **Partial writes:** функція `write_all()` пише в циклі, доки не будуть записані всі `bytes_read` байтів (`buffer + total_written`, `count - total_written`).
- **EINTR:** перервані сигналом `read`/`write` повторюються.
- **Помилки:** обробляються неправильна кількість аргументів, помилки `open` source/destination, `read`, `write` і `close` (помилка запису може виявитися лише при `close`). Якщо не відкрився destination, source закривається.
- **Код виходу:** 0 — успіх, 1 — будь-яка помилка.

### Перевірка

```
$ printf 'Operating Systems\nComputer Architecture\n' > source.txt
$ ./file_copy source.txt destination.txt
$ cmp source.txt destination.txt
$ echo $?
0
```

Бінарні дані (власний executable, 16 360 байтів) і великий файл (5 MB випадкових байтів), а також порожній файл:

```
$ ./file_copy file_copy copy_of_file_copy && cmp file_copy copy_of_file_copy; echo $?
0
$ head -c 5000000 /dev/urandom > big.bin
$ ./file_copy big.bin big_copy.bin && cmp big.bin big_copy.bin; echo $?
0
$ : > empty.txt; ./file_copy empty.txt empty_copy.txt   -> exit 0, розмір 0
```

Помилки:

```
$ ./file_copy
Usage: ./file_copy <source> <destination>          (exit 1)
$ ./file_copy nope.txt x.txt
open source: No such file or directory             (exit 1)
$ ./file_copy source.txt /no_such_dir/x.txt
open destination: No such file or directory        (exit 1)
$ ./file_copy /workspaces x.txt
read: Is a directory                                (exit 1)
```

`strace` для випадку з неіснуючим каталогом показує, що source закривається:

```
openat(AT_FDCWD, "source.txt", O_RDONLY) = 3
openat(AT_FDCWD, "/no_such_dir/x.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = -1 ENOENT
close(4)  = 0                        <- службовий дубль stderr, який робить сам perror() у glibc
open destination: No such file or directory
close(3)  = 0                        <- наш close(source)
```

**Чому один цикл копіює і текст, і executable?** На рівні `read`/`write` немає «тексту» — є лише послідовність байтів. Програма не інтерпретує їх (не шукає `\n`, не перетворює кодування), тож копіює будь-який файл байт у байт.

### `strace` для `file_copy`

```
$ strace -e trace=openat,read,write,close ./file_copy source.txt destination.txt
openat(AT_FDCWD, "source.txt", O_RDONLY) = 3                                   <- open(argv[1])
openat(AT_FDCWD, "destination.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 4        <- open(argv[2])
read(3, "Operating Systems\nComputer Archi"..., 4096) = 40                    <- read(source, buffer, 4096)
write(4, "Operating Systems\nComputer Archi"..., 40) = 40                     <- write_all(destination, …, 40)
read(3, "", 4096)                       = 0                                   <- EOF, вихід з циклу
close(3)                                = 0                                   <- close(source)
close(4)                                = 0                                   <- close(destination)
```

Для 5-MB файла (`strace -c`): 1221 `write` і 1223 `read`. 5 000 000 / 4096 = 1220 повних блоків + 1 неповний (2 880 байтів) = 1221 блок. Зайві два `read` — це читання EOF (`= 0`) і читання ELF-заголовка `libc` завантажувачем. Кількість `write` дорівнює кількості блоків, тобто кожен `write` записав увесь блок одразу (partial write на звичайному файлі не трапився, але код готовий до нього).

### Повний data path

```
SOURCE FILE (source.txt)
      │
      │ read(3, buffer, 4096)
      ▼
══════════════ Kernel ══════════════
  fd 3 → таблиця відкритих файлів → inode, offset
  копіювання даних (page cache → user buffer)
══════════════════════════════════
      │
      ▼
Process Virtual Memory
  char buffer[4096]   (стек main, віртуальні сторінки, відображені MMU на фізичні frames)
      │
      │ write(4, buffer, n)
      ▼
══════════════ Kernel ══════════════
  fd 4 → таблиця відкритих файлів → inode, offset
  копіювання user buffer → page cache → диск
══════════════════════════════════
      │
      ▼
DESTINATION FILE (destination.txt)
```

## Інтеграційне питання

```c
char buffer[4096];
read(fd, buffer, sizeof(buffer));
```

1. `buffer` — масив у стеку процесу, тобто діапазон **віртуальних адрес** (рівно одна **page** на 4096 байтів, якщо масив вирівняний, або частини двох).
2. `fd` — індекс у таблиці дескрипторів **process**, а не ім'я файла.
3. `read` — це **system call**: CPU переходить у kernel mode.
4. **Kernel** за `fd` знаходить відкритий **file** і його offset, виконує I/O (або бере дані з page cache) і копіює байти за віртуальною адресою `buffer`.
5. Під час копіювання **MMU** перекладає віртуальні адреси буфера у фізичні через page table. Якщо сторінка ще не відображена, стається page fault і ядро її виділяє.
6. Ядро повертає кількість байтів, зсуває offset і повертає керування в user mode — дані тепер у **buffer**.

---

## Контрольні питання

1. **Virtual address** — адреса в адресному просторі процесу, яку бачить програма.
2. **Virtual vs physical:** фізична адреса — реальна адреса в RAM. Віртуальну MMU перекладає у фізичну через page table.
3. **Virtual address space** — увесь діапазон адрес, доступний процесу, з власною картою відображень.
4. **Чому два процеси мають однакову virtual address?** У кожного своя page table, тож та сама віртуальна адреса відображається на різні фізичні frames (див. `fork_memory` у Lab 4).
5. **Page** — блок віртуальної пам'яті фіксованого розміру (тут 4096 байтів).
6. **Page frame** — блок фізичної пам'яті такого самого розміру, в який відображається page.
7. **Page table** — структура ядра (по одній на процес), що зберігає відповідність page → frame і права доступу.
8. **MMU** — апаратний блок CPU, який при кожному доступі перекладає адреси й перевіряє права.
9. **TLB** — кеш у MMU з нещодавніми перекладами page → frame, щоб не ходити в page table щоразу.
10. **TLB miss vs page fault:** TLB miss — переклад не в кеші, але є в page table (апаратура довантажує, швидко). Page fault — у page table немає валідного відображення або порушено права, тож потрібне ядро.
11. **Page fault** — виняток, коли сторінки немає в пам'яті або доступ заборонений.
12. **Чи page fault завжди помилка?** Ні. Більшість — нормальні (перший доступ до сторінки після `malloc`, copy-on-write, підвантаження з диска). Помилкою є лише доступ до невалідної адреси (`SIGSEGV`).
13. **Ізоляція процесів:** кожен процес бачить лише свої відображення, а до чужих фізичних frames віртуальної адреси в нього просто немає.
14. **`r`, `w`, `x`:** читання, запис, виконання.
15. **Чому код не writable?** Щоб помилки чи атаки не могли змінити інструкції, а також щоб одну копію коду можна було ділити між процесами.
16. **Чому `malloc` ≠ RAM?** Він резервує віртуальні адреси, а фізичні frames видаються лише при першому доступі (VmRSS 1.7 MB → 104 MB тільки після запису).
17. **File descriptor** — ціле число, індекс у таблиці відкритих файлів процесу.
18. **Pathname vs fd:** pathname — ім'я у файловій системі, а fd — дескриптор вже відкритого ресурсу зі станом (режим, offset).
19. **0, 1, 2** — stdin, stdout, stderr.
20. **`open()`** — знаходить файл за шляхом, перевіряє права, створює запис у таблиці відкритих файлів і повертає найменший вільний fd.
21. **`read()` повертає** кількість прочитаних байтів, 0 при EOF, −1 при помилці.
22. **`read() == 0`** — кінець файла (або закритий write-end у pipe).
23. **`write()` повертає** кількість записаних байтів або −1.
24. **Partial writes** — `write` може записати менше (pipes, сокети, сигнали, нестача місця), тому треба дописувати решту в циклі.
25. **File offset** — поточна позиція у відкритому файлі, яку зсувають `read`/`write`.
26. **`lseek()`** — змінює offset (довільний доступ).
27. **POSIX I/O vs stdio:** POSIX (`read`/`write`) — прямі system calls з fd, без буфера в user space. stdio (`printf`/`fwrite`) — бібліотека поверх них з власним буфером і `FILE *`.
28. **Чому `printf()` не одразу `write()`?** Він накопичує дані в буфері stdio, щоб робити менше дорогих system calls.
29. **Buffering** — накопичення даних у пам'яті та передача їх великими блоками.
30. **`fflush()`** — примусово скидає буфер stdio в ядро.
31. **Чому `>` працює без зміни коду?** Shell змінює, на що вказує fd 1 (через `dup2`) до запуску програми, а програма просто пише в fd 1.
32. **Чому `file_copy` копіює і text, і binary?** Працює з байтами, не інтерпретуючи їх.
33. **Де `buffer` під час `read()`?** Логічно — у віртуальній пам'яті процесу (стек), фізично — у frame RAM, на який MMU відображає ці сторінки. Ядро копіює дані саме туди.
34. **Як fd, virtual memory і system call взаємодіють:** program передає fd (що читати) і віртуальну адресу буфера (куди), system call переводить у ядро, ядро за fd знаходить файл, а за віртуальною адресою через page table — куди копіювати.

## Висновок

Програма бачить лише віртуальні адреси: код, дані, heap, stack і бібліотеки — це окремі mappings у `/proc/PID/maps` з різними правами (`r-x` для коду, `rw-` для даних), які зміщуються ASLR. Пам'ять ділиться на сторінки по 4096 байтів, і фізичні frames видаються ліниво: `malloc(100 MB)` одразу збільшив VmSize, а VmRSS — лише після запису. Доступ до невідображеної адреси зупиняється MMU і ядром через `SIGSEGV`. З файлами процес працює через дескриптори: 0/1/2 — стандартні потоки, `open()` дає найменший вільний (3), offset рухається з кожним `read`, а `lseek` його змінює. Перенаправлення працює зміною того, на що вказує дескриптор, а буферизація stdio може змінити порядок виводу, доки не викликати `fflush`. `file_copy` поєднує обидві теми: дані з ядра потрапляють у віртуальний буфер процесу і звідти знову в ядро, з обробкою partial writes і всіх помилок.
