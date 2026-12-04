# Lab 4. Процеси, системні виклики та fork() / exec() / wait()

**Студент:** Чернявський О.І., група КН-24  
**Середовище:** Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, strace

Компіляція: `gcc -Wall -Wextra file.c -o file`, без попереджень.

Додатково до обов'язкових файлів є:

- `show_pid.c` — маленька програма для перевірки PID після `exec()` (завдання 22);
- `fork_count.c` — експеримент із двома `fork()` (завдання 15);
- `exec_basic pid` — режим `exec_basic.c`, який запускає `./show_pid`;
- `zombie wait` — режим `zombie.c`, у якому parent викликає `wait()`.

---

## Завдання 1. Program та Process (`process_info.c`)

```
$ ./process_info
PID: 661
PPID: 590

$ ps -p 661               # другий термінал
  PID TTY          TIME CMD
  661 ?        00:00:00 process_info
$ file process_info
process_info: ELF 64-bit LSB pie executable, x86-64, ...
```

- **Де executable до запуску?** На диску, у файлі `process_info` (ELF).
- **PID** — унікальний номер процесу, який видає ядро.
- **Чому PID не властивість executable?** У файлі PID немає: ядро призначає його під час створення процесу, і кожен запуск отримує новий.
- **PPID** — PID батьківського процесу, що створив цей.
- **Хто parent?** Shell (bash, PID 590), з якого запущено програму.

## Завдання 2. Один program — декілька processes

Запустив `process_info` тричі у фоні з того самого shell:

| Instance | PID | PPID |
|---|---|---|
| Process 1 | 661 | 590 |
| Process 2 | 662 | 590 |
| Process 3 | 663 | 590 |

(PPID однаковий, бо всі три запущено з одного shell; у трьох окремих терміналах PPID були б різні bash-процеси.)

**Чому один executable дав три PID?** Executable — лише інструкції на диску. Кожен запуск ОС створює окремий процес зі своїм PID, пам'яттю і станом, і всі вони виконують ту саму програму незалежно.

**Program vs Process:** програма — це пасивний файл з кодом і даними, а процес — активний екземпляр виконання цієї програми, якому ОС виділила PID, адресний простір і ресурси.

## Завдання 3. Спостереження через `/proc`

```
$ tr '\0' ' ' < /proc/661/cmdline
./process_info
$ grep -E '^(Name|State|Pid|PPid):' /proc/661/status
Name:   process_info
State:  S (sleeping)
Pid:    661
PPid:   590
$ readlink /proc/661/exe
/workspaces/computer-systems-course/labs/lab04-processes/process_info
$ head -n 6 /proc/661/maps
56152b86c000-56152b86d000 r--p 00000000 fe:00 811507   .../process_info
56152b86d000-56152b86e000 r-xp 00001000 fe:00 811507   .../process_info
56152b86e000-56152b86f000 r--p 00002000 fe:00 811507   .../process_info
56152b86f000-56152b870000 r--p 00002000 fe:00 811507   .../process_info
56152b870000-56152b871000 rw-p 00003000 fe:00 811507   .../process_info
56154d389000-56154d3aa000 rw-p 00000000 00:00 0        [heap]
```

| Інформація | Результат |
|---|---|
| Process name | `process_info` |
| PID | 661 |
| PPID | 590 |
| State | `S (sleeping)` |
| Executable | `/workspaces/computer-systems-course/labs/lab04-processes/process_info` |

- **Чи `/proc/PID` — це сам процес?** Ні. Це віртуальна файлова система: ядро генерує ці «файли» на льоту з власних структур даних про процес. На диску їх немає.
- **Що з `/proc/PID` після завершення?** Каталог зникає: `ls /proc/661` → `No such file or directory`.
- **Чому `/proc` корисний?** Він робить видимим внутрішній стан процесу (стан, батька, карту пам'яті, дескриптори) через звичайне читання файлів, без спеціальних інструментів.

## Завдання 4. System calls (`hello.c`)

```
$ strace -e write ./hello
write(1, "Hello from process!\n", 20Hello from process!
) = 20
+++ exited with 0 +++
```

Інтерпретація `write(1, "Hello from process!\n", 20) = 20`:

- `1` — file descriptor stdout;
- `"Hello…"` — буфер (адреса даних у пам'яті процесу);
- `20` — кількість байтів;
- `= 20` — ядро записало всі 20 байтів.

Шлях: `printf()` → буфер stdio у libc → system call `write` → kernel → stdout (термінал).

## Завдання 5. Library function vs System call (`output.c`)

**У терміналі** (stdout — tty, line-buffered):

```
$ strace -e write ./output
write(1, "Output using printf\n", 20Output using printf
) = 20
write(1, "Output using write\n", 19Output using write
) = 19
```

**З перенаправленням у файл** (stdout — не tty, fully buffered):

```
$ strace -e write ./output > out.txt
write(1, "Output using write\n", 19) = 19
write(1, "Output using printf\n", 20) = 20
$ cat out.txt
Output using write
Output using printf
```

Видно два `write`: один від `printf` (через libc), другий — наш прямий. Цікаво, що **порядок змінився**: коли stdout не є терміналом, stdio буферизує вивід повністю, і текст `printf` потрапляє в ядро лише при `exit()`, тобто вже після нашого `write`.

**Різниця:** `printf()` — бібліотечна функція libc, яка працює в user space: форматує рядок і накопичує його в буфері. `write()` — обгортка над system call: управління переходить у ядро, і дані передаються одразу. Тому кількість і момент `write`-викликів від `printf` залежать від буферизації, а не від кількості викликів `printf`.

## Завдання 6. Перший `fork()` (`fork_basic.c`)

```
Before fork: PID=709
PARENT: PID=709, child PID=710, fork returned=710
CHILD: PID=710, PPID=709, fork returned=0
```

```
Parent PID = 709
Child PID  = 710
Child PPID = 709
```

- **Процесів до `fork()`:** 1.
- **Після успішного `fork()`:** 2.
- **Значення `fork()` у parent:** PID дитини (710).
- **Значення у child:** 0.
- **Чому один рядок дає два шляхи?** `fork()` копіює процес разом зі станом виконання, тож **обидва** процеси повертаються з того самого виклику `fork()` і продовжують з наступного рядка. Відрізняються вони лише значенням `pid`, тому `if (pid == 0)` розводить їх у різні гілки.

`fflush(stdout)` перед `fork()` потрібен, щоб текст із буфера stdio не скопіювався в дитину й не був надрукований двічі.

## Завдання 7. Чи можна передбачити порядок?

Я запустив програму 4 рази. В усіх запусках parent надрукував першим, але в 4-му запуску видно цікаву річ:

```
Before fork: PID=715
PARENT: PID=715, child PID=716, fork returned=716
CHILD: PID=716, PPID=1, fork returned=0
```

У дитини `PPID=1`: parent встиг завершитися раніше, ніж дитина викликала `getppid()`, і її «усиновив» init (PID 1). Це доводить, що процеси після `fork()` виконуються незалежно, і порядок визначає планувальник. **Гарантувати порядок програма не може** без синхронізації (наприклад, `wait()`).

## Завдання 8. `fork()` та незалежність пам'яті (`fork_memory.c`)

**Прогноз:** child не побачить 300 — у нього своя копія `value`.

```
Before fork: value=100, address=0x55c9103ce010
PARENT: PID=738 value=300 address=0x55c9103ce010
CHILD: PID=739 value=200 address=0x55c9103ce010
```

Прогноз підтвердився: parent має 300, child — 200, і зміни одного не впливають на іншого. При цьому **адреса `&value` однакова** (`0x55c9103ce010`) в обох процесах. Це віртуальна адреса: в кожного процесу свій адресний простір, і одна й та сама віртуальна адреса відображається на різні фізичні сторінки (після запису спрацьовує copy-on-write).

## Завдання 9. `fork()` через `strace`

```
$ strace -f -e trace=process ./fork_basic
execve("./fork_basic", ["./fork_basic"], ...) = 0
Before fork: PID=749
clone(child_stack=NULL, flags=CLONE_CHILD_CLEARTID|CLONE_CHILD_SETTID|SIGCHLD,
      child_tidptr=0x7f3f2c11ba10) = 750
PARENT: PID=749, child PID=750, fork returned=750
CHILD: PID=750, PPID=749, fork returned=0
[pid   749] exit_group(0)               = ?
[pid   750] exit_group(0)               = ?
```

- **Створення child:** у trace немає рядка `fork(...)` — glibc реалізує `fork()` через system call **`clone`** (з прапорцем `SIGCHLD` і без спільної пам'яті).
- **PID child:** результат `clone(...) = 750`.
- **Завершення:** `exit_group(0)` для обох процесів.

## Завдання 10. `wait()` (`wait_basic.c`)

```
$ time ./wait_basic
PARENT: waiting for child 753
CHILD: working...
CHILD: finished
PARENT: child finished
PARENT: child exit status = 42
real    0m2.016s
```

1. **Що робить parent під час `wait()`?** Блокується (спить) і не витрачає CPU, доки дитина не завершиться.
2. **Чому «PARENT: child finished» не з'являється раніше?** Цей `printf` стоїть після `wait()`, а `wait()` повертає керування лише після завершення child.
3. **`42`** — exit status дитини (значення `return 42` з її `main`).
4. **Чи 42 — PID?** Ні, PID дитини — 753. `wait()` повертає PID, а статус записує в `status`.
5. **Навіщо `WIFEXITED`/`WEXITSTATUS`?** `status` — це упакована ціла величина, що кодує і спосіб завершення (нормальний вихід чи сигнал), і код. `WIFEXITED` перевіряє, що процес завершився сам, а `WEXITSTATUS` дістає код виходу.

## Завдання 11–12. `exec()` (`exec_basic.c`)

```
$ ./exec_basic
Before exec: PID=755
Hello from exec!
```

`perror("execlp")` не виконався: успішний `exec` **замінює образ програми** в поточному процесі, тож повертатися до старого коду нікуди.

Перевірка PID (`./exec_basic pid` запускає `./show_pid`):

```
$ ./exec_basic pid
Before exec: PID=756
New program PID=756
```

```
Before exec PID = 756
After exec PID  = 756
```

| | |
|---|---|
| new process? | **NO** |
| new program? | **YES** |
| same PID? | **YES** |

## Завдання 13. `fork()` + `exec()` (`fork_exec.c`)

```
PARENT: PID=758
PARENT: created child PID=759
CHILD before exec: PID=759
Program started by child
PARENT: child completed
```

```
fork() → створює копію процесу (child 759), обидва продовжують з місця виклику
exec() → у child замінює програму fork_exec на echo (PID 759 зберігається)
wait() → parent блокується, доки echo не завершиться, і забирає його статус
```

## Завдання 14. Launcher (`launcher.c`)

```
$ ./launcher date
Started child PID=762
Fri Dec  4 22:47:24 EET 2026
Child exit status: 0

$ ./launcher whoami
Started child PID=765
root
Child exit status: 0

$ ./launcher uname
Started child PID=768
Linux
Child exit status: 0

$ ./launcher nosuchprog
Started child PID=771
execlp: No such file or directory
Child exit status: 1
```

Launcher реалізує ядро поведінки shell: `fork` → `exec` у дитині → `wait` у батька → показати результат.

## Завдання 15. Process states (`states.c`)

```
$ grep State /proc/773/status
State:  S (sleeping)
$ ps -o pid,ppid,state,cmd -p 773
  PID  PPID S CMD
  773   772 S ./states
$ cat /proc/773/wchan
hrtimer_nanosleep
```

Під час `sleep()` процес **не** використовує CPU і **не** перебуває у стані running: він у стані waiting/sleeping (`S`). `wchan` показує, що він чекає в ядрі на таймер (`hrtimer_nanosleep`). Витрачати CPU на такий процес немає сенсу — він не може нічого зробити, доки не спрацює таймер. Ядро прибирає його з черги готових і повертає туди лише після пробудження, а CPU тим часом віддає іншим процесам.

## Завдання 16. Zombie process (`zombie.c`)

```
$ ./zombie
PARENT: PID=779, child=781
PARENT: sleeping without wait()
CHILD: PID=781, exiting now

$ ps -o pid,ppid,state,cmd -p 781
  PID  PPID S CMD
  781   779 Z [zombie] <defunct>
$ grep -E 'Name|State' /proc/781/status
Name:   zombie
State:  Z (zombie)
```

Дитина вже завершилася, але parent не викликав `wait()`, тому лишився запис про процес (PID і статус виходу) у стані `Z`/`<defunct>`. Код він не виконує і CPU не використовує.

З `wait()` (`./zombie wait`):

```
CHILD: PID=795, exiting now
PARENT: PID=793, child=795
PARENT: child reaped with wait()
$ ps -o pid,ppid,state,cmd -p 795
  PID  PPID S CMD                  <- процесу 795 більше немає
```

`wait()` забрав exit status, і ядро повністю видалило запис про дитину.

## Завдання 17. `fork()` і кількість процесів

```c
fork();
fork();
printf("PID=%d\n", getpid());
```

**Прогноз:** `printf` виконається 4 рази (2² процеси).

```
P (802)
├── fork #1 → C1 (803)
│              └── fork #2 → C3 (805)
└── fork #2 → C2 (804)
```

```
$ ./fork_count
PID=802 PPID=772
PID=804 PPID=802
PID=803 PPID=802
PID=805 PPID=803
$ ./fork_count | wc -l
4
```

Прогноз підтвердився: 4 рядки. 802 — початковий процес, 803 і 804 — його діти, а 805 — «онук» (створений 803 на другому `fork()`). Для `fork(); fork(); fork();` буде 2³ = 8 процесів.

---

## Фінальне завдання (`process_runner.c`)

`./process_runner PROGRAM [ARGS...]` — програма і аргументи передаються в `execvp` як є, тож працює і `./process_runner ls -l`.

Що робить програма:

- друкує PID parent;
- робить `fflush(stdout)` перед `fork()` (без цього буфер скопіювався б у дитину);
- у child друкує PID/PPID і викликає `execvp`, а якщо той не вдався — пише помилку в stderr і виходить через `_exit(127)` (як у shell);
- parent чекає через `waitpid` (з повтором при `EINTR`) і розрізняє нормальний вихід (`WIFEXITED`) та завершення сигналом (`WIFSIGNALED`).

```
$ ./process_runner date
Parent PID: 811
Creating child...
Parent: created child 812
Child PID: 812
Child PPID: 811
Executing: date
Fri Dec  4 22:48:34 EET 2026
Child 812 completed
Exit status: 0
Parent continues
```

Перевірка інших випадків:

```
$ ./process_runner false
...
Child 815 completed
Exit status: 1
Parent continues

$ ./process_runner no_such_program
...
Executing: no_such_program
execvp(no_such_program): No such file or directory
Child 818 completed
Exit status: 127
Parent continues

$ ./process_runner sleep 5         # дитину вбили через kill -TERM
...
Child 822 completed
Terminated by signal: 15 (Terminated)
Parent continues

$ ./process_runner
Usage: ./process_runner PROGRAM [ARGS...]
```

### Аналіз через `strace`

```
$ strace -f -e trace=process ./process_runner date
```

**1. Створення процесу:**

```
clone(child_stack=NULL, flags=CLONE_CHILD_CLEARTID|CLONE_CHILD_SETTID|SIGCHLD,
      child_tidptr=0x7f9aa0613a10) = 842
```

`fork()` у коді → `clone` у ядрі, повертає PID дитини 842.

**2. Запуск нового program image:**

```
[pid   842] execve("/usr/local/bin/date", ["date"], ...) = -1 ENOENT (No such file or directory)
[pid   842] execve("/usr/bin/date", ["date"], ...) = 0
```

`execvp()` — бібліотечна функція: сама перебирає каталоги з `PATH` і викликає system call `execve` для кожного, доки не вдасться.

**3. Очікування й завершення дитини:**

```
[pid   841] wait4(842,  <unfinished ...>
[pid   842] exit_group(0)               = ?
<... wait4 resumed>[{WIFEXITED(s) && WEXITSTATUS(s) == 0}], 0, NULL) = 842
--- SIGCHLD {si_signo=SIGCHLD, si_code=CLD_EXITED, si_pid=842, ...} ---
```

`waitpid()` → system call `wait4`, parent заблокований, поки дитина не виконає `exit_group(0)`, а ядро ще й надсилає батькові `SIGCHLD`.

```
C-код:        fork()        execvp()           waitpid()
                │              │                   │
libc/POSIX:     ▼              ▼ (перебір PATH)    ▼
kernel:       clone        execve × N            wait4  ◄── exit_group + SIGCHLD
```

---

## Контрольні питання

1. **Program vs process:** програма — файл з кодом, процес — її запущений екземпляр зі своїм PID, пам'яттю та станом.
2. **PID** — ідентифікатор процесу.
3. **PPID** — ідентифікатор батьківського процесу.
4. **Чому один executable має кілька PID?** Кожен запуск створює новий незалежний процес.
5. **`/proc/PID`** — інтерфейс ядра для читання стану процесу як файлів.
6. **System call** — контрольований перехід з user mode у kernel mode, щоб попросити ядро виконати привілейовану операцію (I/O, створення процесу, пам'ять).
7. **Function call vs system call:** звичайний виклик — перехід усередині user space, а system call змінює рівень привілеїв і передає керування ядру (інструкція `syscall`), що значно дорожче.
8. **`strace`** показує system calls процесу, їхні аргументи й результати, а також сигнали.
9. **`fork()`** створює новий процес — копію викликаючого.
10. **Після одного успішного `fork()`:** 2 процеси.
11. **Чому `fork()` повертає 0 у child?** Щоб дитина могла відрізнити себе від батька. Свій PID вона дізнається через `getpid()`, а батько має знати PID дитини, тому отримує його.
12. **Parent отримує** PID дитини (або −1 при помилці).
13. **Чи спільна змінна `value`?** Ні, у кожного своя копія.
14. **Однакові virtual addresses** — бо адресні простори окремі: та сама віртуальна адреса відображається на різні фізичні сторінки.
15. **`exec()`** замінює програму поточного процесу новою.
16. **Чи створює `exec()` процес?** Ні.
17. **PID після `exec()`** не змінюється.
18. **`wait()`** блокує parent до завершення child, забирає його exit status і прибирає zombie.
19. **Exit status** — код завершення (0–255), який процес повертає батькові; 0 означає успіх.
20. **Zombie** — завершений процес, чий статус ще не забрав parent.
21. **Чи виконує zombie інструкції?** Ні.
22. **Ready / Running / Waiting:** Ready — готовий, чекає на CPU; Running — зараз виконується на CPU; Waiting — заблокований до події (I/O, таймер, `wait`), CPU йому не потрібен.
23. **Чому порядок після `fork()` не гарантований?** Обидва процеси незалежно плануються scheduler'ом, на різних ядрах або в різних квантах часу.
24. **Зв'язок із shell:** shell для кожної команди робить `fork` → у дитині `exec(команда)` → `wait` у собі, а потім знову показує prompt.

## Висновок

Executable — лише файл, а процес — його запущений екземпляр, що отримує PID від ядра і стан, видимий через `/proc`. Програми звертаються до ядра через system calls (`write`, `clone`, `execve`, `wait4`), а бібліотечні функції (`printf`, `fork`, `execvp`) — обгортки над ними, іноді з іншими назвами й буферизацією. `fork()` створює копію процесу з окремою пам'яттю (однакові віртуальні адреси, різні значення), `exec()` замінює програму, не змінюючи PID, `wait()` синхронізує parent з child і прибирає zombie. Комбінація `fork → exec → wait` — це основа роботи будь-якого shell, і `process_runner` реалізує саме її.
