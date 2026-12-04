# Lab 7. Pipes, Redirection, Signals та Mini-Shell

**Студент:** Чернявський О.І., група КН-24  
**Середовище:** Ubuntu 24.04.5 LTS, x86_64, GCC 13.3.0, strace

Компіляція: `gcc -Wall -Wextra file.c -o file`, без попереджень.

Додаткові режими:

- `./pipe_no_close fixed` — правильно закриті дескриптори;
- `./signal_parent_child handler` — дитина з власним handler для `SIGTERM`.

> В `strace` нижче `PATH` обмежено до `/usr/bin:/bin` (`env -i PATH=/usr/bin:/bin strace …`), щоб `execvp` не перебирав зайві каталоги. Адреси `0x7f…` скорочено, службові рядки завантажувача (`ld.so`, `libc.so`) прибрано.

---

# Part I. Pipes

## Завдання 1. Створення pipe (`pipe_basic.c`)

```
Read end: 3
Write end: 4
Received: Hello through pipe!
```

`pipe()` створив у ядрі буфер і повернув два дескриптори: `pipefd[0] = 3` — кінець для **читання**, `pipefd[1] = 4` — для **запису**. Дані, записані в 4, читаються з 3 у тому самому порядку (FIFO).

- **Чи pipe — regular file?** Ні. Це буфер у пам'яті ядра без імені на диску (anonymous pipe). У `/proc/PID/fd` він виглядає як `pipe:[4208]`.
- **Чому до нього працюють `read()`/`write()`?** Бо в Unix усе, що є файловим дескриптором, має однаковий інтерфейс. Ядро саме знає, що за fd стоїть pipe, і виконує відповідну операцію.
- **Чому два дескриптори?** Pipe однонаправлений. Два окремі кінці дозволяють передати один процесу (writer), а інший — іншому (reader) і незалежно закривати кожен.

## Завдання 2. Pipe між процесами (`pipe_processes.c`)

```
Child received: Message from parent
```

## Descriptor map

Одразу після `fork()` дитина отримує копії **всіх** дескрипторів:

```
Parent                    Child
fd 3 → pipe read          fd 3 → pipe read
fd 4 → pipe write         fd 4 → pipe write
```

Після закриття непотрібних кінців:

```
Parent                    Child
fd 3 → (closed)           fd 3 → pipe read   ── read()
fd 4 → pipe write ──┐     fd 4 → (closed)
                    │            ▲
                    └──► PIPE ───┘
```

Parent: `close(read end)`, child: `close(write end)`.

## Завдання 3. Що буде без `close()`? (`pipe_no_close.c`)

Дитина читає до EOF (`while ((n = read(...)) > 0)`), а parent пише повідомлення і закриває **свій** write end. В режимі без виправлення дитина **не** закриває свою копію write end.

```
$ ./pipe_no_close
Parent: wrote message and closed its write end, waiting...
Child: got 22 bytes
        <- зависання: «EOF reached» так і не з'являється
```

Стан процесів у цей момент:

```
$ ps -o pid,ppid,stat,wchan:20,cmd -p 1749,1751
  PID  PPID STAT WCHAN                CMD
 1749  1741 S    do_wait              ./pipe_no_close     <- parent чекає в waitpid
 1751  1749 S    anon_pipe_read       ./pipe_no_close     <- child заблокований у read() з pipe
$ ls -l /proc/1751/fd
3 -> pipe:[4208]
4 -> pipe:[4208]       <- у дитини досі відкритий write end!
```

Взаємне очікування: дитина чекає даних або EOF, parent чекає завершення дитини. Програму довелося зупинити (`timeout` → код 124).

З виправленням:

```
$ ./pipe_no_close fixed
Parent: wrote message and closed its write end, waiting...
Child: got 22 bytes
Child: EOF reached, 22 bytes total
Parent: child finished
```

**Чому «pipe порожній» ≠ «EOF»?** Якщо pipe порожній, але **хоч один** write end ще відкритий, ядро вважає, що дані ще можуть надійти, і `read()` **блокується**. `read()` поверне 0 (EOF) лише коли pipe порожній **і** закрито **всі** дескриптори запису в усіх процесах. У нашому випадку останнім «письменником» була сама дитина.

## Завдання 4. Pipe через `strace`

```
$ strace -f -e trace=pipe,pipe2,clone,fork,vfork,read,write,close,wait4 ./pipe_processes
pipe2([3, 4], 0)                        = 0              <- pipe()
clone(...SIGCHLD...) = 1778                               <- fork()
[pid  1777] close(3)                    = 0              <- parent закриває read end
[pid  1778] close(4)                    = 0              <- child закриває write end
[pid  1777] write(4, "Message from parent\n", 20) = 20   <- parent пише
[pid  1778] read(3, "Message from parent\n", 127) = 20   <- child читає
[pid  1777] close(4)                    = 0              <- parent закриває write end
[pid  1777] wait4(1778, ...)                             <- waitpid()
[pid  1778] close(3)                    = 0
[pid  1778] write(1, "Child received: Message from par"..., 36) = 36
[pid  1778] +++ exited with 0 +++
<... wait4 resumed>NULL, 0, NULL)       = 1778
```

`pipe()` у glibc — це system call `pipe2` з прапорцями 0, а `fork()` — `clone`.

# Part II. Redirection

## Завдання 5. `dup2()` (`dup2_output.c`)

```
$ ./dup2_output             <- у терміналі нічого
$ cat redirected.txt
This goes to the file

$ strace -e trace=openat,dup2,close,write ./dup2_output
openat(AT_FDCWD, "redirected.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 3
dup2(3, 1)                              = 1
close(3)                                = 0
write(1, "This goes to the file\n", 22) = 22
```

`dup2(3, 1)` закриває старий fd 1 (термінал) і робить fd 1 копією fd 3:

```
До:            fd 1 → terminal          fd 3 → redirected.txt
dup2(3, 1):    fd 1 ─┐
                     ├─→ redirected.txt
               fd 3 ─┘
close(3):      fd 1 → redirected.txt
```

`printf` нічого не змінював: він так само пише в fd 1 (`write(1, …)`), змінився лише ресурс, на який fd 1 посилається.

## Завдання 6. `exec()` + redirection (`redirect_exec.c`)

Аналог `ls -l > ls-output.txt`:

```
$ ./redirect_exec
Parent: child 1791 finished with status 0, output is in ls-output.txt
$ head -3 ls-output.txt
total 212
-rwxr-xr-x 1 root root 16216 Dec  4 22:57 dup2_output
-rw-r--r-- 1 root root   471 Dec  4 22:56 dup2_output.c
```

Дитина: `open("ls-output.txt")` → `dup2(fd, 1)` → `close(fd)` → `execvp("ls")`. Дескриптори **переживають `exec()`**, тому `ls`, нічого не знаючи про перенаправлення, пише в fd 1, і дані йдуть у файл. `perror("execvp")` виконався б лише при помилці exec.

## Завдання 7. Pipeline (`pipeline.c`)

Аналог `ls -l | wc -l`:

```
$ ./pipeline
21
$ ls -l | wc -l          # перевірка в bash
21
```

```
$ env -i PATH=/usr/bin:/bin strace -f -e trace=pipe2,clone,dup2,close,execve,wait4 ./pipeline
pipe2([3, 4], 0)                        = 0
clone(...) = 1817                                            <- child 1
[pid 1816] clone(...) = 1818                                 <- child 2
[pid 1817] dup2(4, 1)                   = 1                  <- ls: stdout → pipe write
[pid 1817] close(3)                     = 0
[pid 1817] close(4)                     = 0
[pid 1818] dup2(3, 0)                   = 0                  <- wc: stdin ← pipe read
[pid 1818] close(3)                     = 0
[pid 1818] close(4)                     = 0
[pid 1816] close(3)                     = 0                  <- parent закриває обидва кінці
[pid 1816] close(4)                     = 0
[pid 1817] execve("/usr/bin/ls", ["ls", "-l"], ...)
[pid 1818] execve("/usr/bin/wc", ["wc", "-l"], ...)
[pid 1816] wait4(1817, ...)
21
[pid 1816] wait4(1818, ...)
```

### Descriptor map

```
Перед dup2 (обидві дитини):        Після налаштування:          Після exec:
0 → terminal input                 Child 1: 1 → pipe write       ls  stdout
1 → terminal output                Child 2: 0 → pipe read           │
3 → pipe read                      (3 і 4 закриті скрізь,           ▼
4 → pipe write                      включно з parent)             PIPE
                                                                    │
                                                                    ▼
                                                                 wc  stdin
```

Parent закриває обидва кінці **обов'язково**: якби він залишив write end відкритим, `wc` після виходу `ls` бачив би порожній pipe, але не EOF, і чекав би вічно, а parent — його у `waitpid`.

# Part III. Signals

## Завдання 8. `SIGINT` (`signal_int.c`)

```
$ ./signal_int
PID=1833, press Ctrl+C (kill -KILL 1833 to stop)
^C
SIGINT received
^C
SIGINT received
```

Програма не завершується від Ctrl+C: ядро викликає наш handler, а потім `pause()` продовжує чекати. `/proc/PID/status` показує `SigCgt: 0000000000000002` — встановлено обробник для сигналу 2 (біт 1 = SIGINT).

**Чому в handler `write()`, а не `printf()`?** Сигнал приходить асинхронно, у будь-якій точці програми, наприклад посеред `printf` в основному коді, коли внутрішній буфер stdio і його lock у неузгодженому стані. Повторний виклик `printf` з handler може зіпсувати буфер або заблокуватися. `write()` — простий system call без спільного стану в user space, POSIX гарантує, що він **async-signal-safe**.

## Завдання 9. Надсилання сигналу (`signal_parent_child.c`)

Default action:

```
$ ./signal_parent_child
CHILD: PID=1837 waiting for a signal (default action)
PARENT: sending SIGTERM to 1837
PARENT: child was terminated by signal 15 (Terminated)
```

Власний handler:

```
$ ./signal_parent_child handler
CHILD: PID=1839 waiting for a signal (own handler)
PARENT: sending SIGTERM to 1839
CHILD: SIGTERM caught by handler, cleaning up
PARENT: child exited normally with status 7
```

Той самий `kill(pid, SIGTERM)` дав різний результат. У першому випадку дія за замовчуванням — завершити процес (`WIFSIGNALED`, сигнал 15). У другому дитина перехопила сигнал, «прибрала за собою» і завершилася **сама** з кодом 7 (`WIFEXITED`).

**`kill()` не означає «вбити»:** це лише «надіслати сигнал». Що станеться, залежить від сигналу та його disposition у процесі-отримувачі (default, ignore або handler).

## Завдання 10. `SIGKILL`

```
$ ./signal_int &                     # handler для SIGINT встановлено
$ kill -INT 1820                     -> "SIGINT received", процес живий
$ kill -KILL 1820
bash: line 5:  1820 Killed           ./signal_int
$ echo $?
137                                   # 128 + 9
```

`SIGINT` програма перехопила, `SIGKILL` — ні: процес знищено одразу.

**Чому для `SIGKILL` не можна встановити handler?** Ядро забороняє перехоплювати, ігнорувати чи блокувати `SIGKILL` (і `SIGSTOP`) — `sigaction()` для них повертає `EINVAL`. Це гарантований спосіб для адміністратора чи ОС зупинити будь-який процес, навіть завислий або зловмисний. Тому handler не виконується, і програма не може «прибрати за собою».

# Part IV. Mini-Shell

## Архітектура (`mini_shell.c`)

```
START
  │  signal(SIGINT, SIG_IGN), signal(SIGQUIT, SIG_IGN)     <- shell не помирає від Ctrl+C
  ▼
print "myshell> " ── fgets ──► EOF (Ctrl+D)? ──► вихід
  │
  ▼
space_operators: "echo hi>f" → "echo hi > f",  "ls|wc" → "ls | wc"
  │
  ▼
є '|' ? ──так──► parse лівої та правої частини ──► run_pipeline
  │                                                 pipe()
  ні                                                fork → child1: SIG_DFL, dup2(write→1), close×2, [> file], execvp
  ▼                                                 fork → child2: SIG_DFL, dup2(read→0),  close×2, [> file], execvp
parse_command (strtok_r): argv[] + outfile          parent: close×2, waitpid×2
  │
  ├── exit [N] ──► завершити сам shell (без fork)
  ├── cd [dir] ──► chdir() у самому shell (без fork); без аргументу — $HOME
  └── зовнішня ──► run_simple: fork → child: SIG_DFL, [open + dup2 + close], execvp
                                        parent: waitpid
  ▼
наступний prompt
```

Основні рішення:

- **Токенізація** — `strtok_r` по пробілах і табах. Оператори `|` і `>` спершу «розсуваються» пробілами, тож `echo hi>out.txt` теж працює.
- **`> file`** може стояти в будь-якій частині команди. Також працює `ls | wc -l > count.txt`.
- **`_exit()`** у дитині після невдалого `exec`, щоб не виконувати `atexit`-обробники й не скидати буфери stdio батька вдруге. Код 127 — «команду не знайдено», як у bash.
- **Сигнали:** shell ігнорує `SIGINT`/`SIGQUIT`, кожна дитина перед `exec` відновлює `SIG_DFL`. Ctrl+C надсилається всій foreground-групі процесів терміналу: shell його ігнорує, а команда завершується. Після цього shell один раз переводить рядок, щоб prompt не злипався з `^C`.
- **Помилки:** обробляються помилки `fork`, `pipe`, `open`, `dup2`, `execvp`, `chdir`, `waitpid` (з повтором при `EINTR`) і синтаксичні помилки (`>` без файла, порожня сторона `|`, більше одного `|`) — shell при цьому продовжує роботу.
- **`system()` не використовується.**

### `cd` має бути built-in

Неправильний варіант:

```
Shell ── fork ──► Child ── chdir("/tmp") ── exit
  │
  └── pwd → стара директорія
```

Поточна директорія — атрибут **процесу**. `chdir()` у дитині змінив би директорію лише дитини, яка одразу завершується. Тому `cd` має виконувати сам процес shell. Так само `exit` має завершити сам shell, а не дитину.

## Перевірка обов'язкового сценарію

Запуск через справжній псевдотермінал (Ctrl+C надсилався як байт `0x03`, як від клавіатури):

```
myshell> pwd
/workspaces/computer-systems-course/labs/lab07-ipc-shell
myshell> ls -l
total 216
-rwxr-xr-x 1 root root 16216 Dec  4 22:57 dup2_output
...
myshell> echo Hello Systems
Hello Systems
myshell> cd /tmp
myshell> pwd
/tmp
myshell> echo test > test.txt
myshell> cat test.txt
test
myshell> ls -l | wc -l
38
myshell> sleep 30
^C
myshell> echo still-running
still-running
myshell> sleep 30 | cat
^C
myshell> echo alive
alive
myshell> exit
```

`sleep 30` і навіть пайплайн `sleep 30 | cat` перериваються Ctrl+C, а shell лишається живим і продовжує працювати. (Ctrl+C на порожньому prompt shell просто ігнорує, як і належить за спрощеною моделлю.)

Помилки й додаткові випадки:

```
myshell> cd /no/such/dir
myshell: cd: /no/such/dir: No such file or directory
myshell> command_that_does_not_exist
myshell: command_that_does_not_exist: No such file or directory
myshell> echo hello>out2.txt
myshell> cat out2.txt
hello
myshell> ls | wc -l > count.txt
myshell> cat count.txt
37
myshell> echo a | | b
myshell: only one '|' is supported
myshell> echo >
myshell: syntax error: expected file name after '>'
myshell> | wc
myshell: syntax error: empty command around '|'
myshell> cd
myshell> pwd
/root
myshell> exit 3
$ echo $?
3
```

(Також `yes | head -3` коректно завершується: `yes` отримує `SIGPIPE`, коли `head` закрив pipe, і shell, як і bash, не виводить про це повідомлення. Інші сигнали показуються, наприклад `[terminated by signal 15: Terminated]`.)

## Mini-shell через `strace`

```
$ printf 'echo hello > output.txt\nls | wc -l\nexit\n' | \
  env -i PATH=/usr/bin:/bin strace -f -e trace=process,pipe,pipe2,dup2,openat,close,read,write ./mini_shell
```

**`echo hello > output.txt`:**

```
1915  read(0, "echo hello > output.txt\nls | wc "..., 4096) = 40        <- fgets
1915  clone(...SIGCHLD...) = 1916                                     <- fork
1915  wait4(1916, ...)                                                <- waitpid
1916  openat(AT_FDCWD, "output.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 3
1916  dup2(3, 1)                        = 1                           <- stdout → файл
1916  close(3)                          = 0
1916  execve("/usr/bin/echo", ["echo", "hello"], ...) = 0
1916  exit_group(0)
```

**`ls | wc -l`:**

```
1915  pipe2([3, 4], 0)                  = 0                           <- pipe
1915  clone(...) = 1917                                               <- child 1 (ls)
1915  clone(...) = 1918                                               <- child 2 (wc)
1915  close(3)                          = 0                           <- shell закриває обидва кінці
1915  close(4)                          = 0
1915  wait4(1917, ...)
1917  dup2(4, 1)                        = 1
1918  dup2(3, 0)                        = 0
1917  execve("/usr/bin/ls", ["ls"], ...)
1918  execve("/usr/bin/wc", ["wc", "-l"], ...)
1917  write(1, "dup2_output\ndup2_output.c\nls-out"..., 292) = 292   <- ls пише в pipe
1918  read(0, ...)                                                    <- wc читає з pipe
1917  exit_group(0)
1915  wait4(1918, ...)
1918  exit_group(0)
```

Кожна операція в trace відповідає блоку архітектури вище: `read` — читання рядка, `clone` — `fork`, `openat`+`dup2`+`close` — перенаправлення, `pipe2`+`dup2` — пайплайн, `execve` — запуск програми, `wait4` — очікування.

## Фінальна схема

```
USER
  │
  ▼
MINI-SHELL (user-space процес)
  read + parse
  │
  ├── Built-in: cd / exit ─────────────► chdir() / завершення shell
  │
  ├── Command ──► fork ──► Child ──► [open + dup2] ──► execvp
  │
  └── Pipeline ─► pipe() ─┬─► Child 1 ──► dup2(write→1) ──► execvp(left)
                          └─► Child 2 ──► dup2(read→0)  ──► execvp(right)
  │
  ▼ system calls: clone, execve, wait4, pipe2, dup2, openat, close, read, write
KERNEL ──► Processes · Files · Pipes · Signals
  │
  ▼
CPU / Memory / I/O
```

---

## Контрольні питання

1. **IPC** (Inter-Process Communication) — механізми обміну даними між процесами з окремими адресними просторами: pipes, сигнали, сокети, спільна пам'ять тощо.
2. **`pipe()`** створює однонаправлений канал у ядрі та два дескриптори до нього.
3. **`pipefd[0]`** — кінець для читання.
4. **`pipefd[1]`** — кінець для запису.
5. **Чому `read()`/`write()`?** Pipe доступний через файловий дескриптор, а ядро надає єдиний інтерфейс для всіх типів дескрипторів.
6. **Дескриптори child після `fork()`** — копії всіх дескрипторів батька, що вказують на ті самі відкриті ресурси (включно з обома кінцями pipe).
7. **Навіщо закривати непотрібні кінці?** Щоб reader отримав EOF (поки існує хоч один write end, EOF не буде), щоб writer отримав `SIGPIPE`, коли читачів не лишилося, і щоб не витрачати дескриптори.
8. **Коли `read()` з pipe повертає EOF?** Коли pipe порожній і закриті всі write ends в усіх процесах.
9. **Якщо parent залишить write end відкритим** — reader (наприклад, `wc`) ніколи не отримає EOF, і пайплайн зависне (показано в `pipe_no_close`).
10. **`dup2(old, new)`** — робить `new` копією `old` (спершу закриваючи `new`), обидва вказують на той самий відкритий ресурс.
11. **Як реалізується `>`?** У дитині перед `exec`: `open(file)` → `dup2(fd, 1)` → `close(fd)` → `execvp`.
12. **Чому програма не має знати про перенаправлення?** Вона просто пише в fd 1, а куди він веде, вирішує той, хто її запустив. Так кожна програма автоматично працює з файлами, pipe і терміналом (композиція Unix-інструментів).
13. **Signal** — асинхронне повідомлення процесу від ядра або іншого процесу (Ctrl+C, завершення дитини, помилка доступу до пам'яті).
14. **`SIGINT` / `SIGTERM` / `SIGKILL` / `SIGCHLD`:** `SIGINT` (2) — переривання з клавіатури (Ctrl+C); `SIGTERM` (15) — ввічливий запит завершитися, можна перехопити; `SIGKILL` (9) — примусове знищення, перехопити не можна; `SIGCHLD` (17) — повідомлення батькові, що дитина завершилася або зупинилася (видно в `strace`).
15. **Handler** — функція, яку ядро викликає замість дії за замовчуванням при надходженні сигналу. Встановлюється через `sigaction()`.
16. **Чому не можна перехопити `SIGKILL`?** Щоб завжди був гарантований спосіб зупинити процес.
17. **Чому `printf()` не підходить для handler?** Він не async-signal-safe: використовує спільний буфер і lock, які можуть бути в неузгодженому стані в момент сигналу.
18. **Async-signal-safe function** — функція, яку безпечно викликати з handler навіть якщо сигнал перервав будь-який код (POSIX наводить список: `write`, `_exit`, `kill`, …).
19. **Чому shell — user-space програма?** Він лише читає рядки та викликає system calls (`fork`, `exec`, `wait`, `pipe`, `dup2`), привілеї ядра йому не потрібні. Ми написали власний shell без жодних змін у ядрі.
20. **`fork()` у shell** — створює процес для команди, щоб сам shell продовжив жити.
21. **`exec()`** — замінює образ дитини потрібною програмою, зберігаючи PID і дескриптори (тому перенаправлення працює).
22. **`waitpid()`** — shell чекає завершення foreground-команди, забирає її статус і не дає дитині стати zombie.
23. **Чому `cd` — built-in?** Робоча директорія належить процесу, тож змінити її для shell може лише сам shell.
24. **Чому `exit` виконує сам shell?** Завершитися має саме процес shell, а дитина після `fork` завершила б лише себе.
25. **Чому не `system()`?** Він сам запускає `/bin/sh -c` і приховує `fork/exec/wait/pipe/dup2` — саме те, що ми вивчаємо.
26. **Дескриптори після `exec()`** зберігаються (якщо не позначені `O_CLOEXEC`). Тому `dup2` до `exec` налаштовує stdin/stdout нової програми.
27. **Як `fork` + `pipe` + `dup2` створюють pipeline?** `pipe` створює канал, `fork` двічі дає два процеси, що успадковують його кінці, `dup2` підставляє кінці на місце stdout першого і stdin другого, а `exec` запускає програми, які нічого не знають про pipe.
28. **Чому процеси пайплайну виконуються конкурентно?** Це окремі процеси, а pipe має обмежений буфер (64 KiB у Linux): writer блокується, коли буфер повний, reader — коли порожній, і вони працюють поперемінно або паралельно на різних ядрах. У `strace` видно, як `wc` вже чекав у `read(0, …)`, поки `ls` ще писав.
29. **Reader завершився, а writer пише** — `write()` отримує `EPIPE`, а процес — сигнал `SIGPIPE`, дія якого за замовчуванням — завершення (видно для `yes | head -1`: `write(...) = -1 EPIPE` → `killed by SIGPIPE`).
30. **Що закриває parent після створення пайплайну?** Обидва кінці pipe (`pipefd[0]` і `pipefd[1]`), а потім чекає обидві дитини.

## Висновок

Pipe — це буфер у ядрі з двома дескрипторами, і EOF на ньому настає лише тоді, коли закрито **всі** write ends: забутий `close` у дитині призвів до вічного блокування в `read`. `dup2` дозволяє підмінити stdin/stdout, а оскільки дескриптори переживають `exec`, будь-яка програма без змін пише у файл або в pipe. Сигнали — асинхронні повідомлення: `SIGINT` і `SIGTERM` можна перехопити (handler має використовувати лише async-signal-safe функції), а `SIGKILL` — ні. Mini-shell об'єднує все це: `fork → [open/dup2] → exec → waitpid` для команд, `pipe` + два `fork` + `dup2` для пайплайну, `cd`/`exit` як built-ins у самому процесі shell, і ігнорування `SIGINT` у shell з відновленням `SIG_DFL` у дітях, щоб Ctrl+C зупиняв команду, а не shell.
