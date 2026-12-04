# Архітектура ЕОМ, операційні системи та системне програмування

Лабораторні роботи курсу (викладач — Лукутін).  
**Студент:** Чернявський Олександр, група КН-24, Університет «КРОК».

| Lab | Тема | Каталог | Фінальна програма |
|---|---|---|---|
| 1 | Представлення даних у пам'яті | [`labs/lab01-data-representation`](labs/lab01-data-representation) | `inspect.c` |
| 2 | Від C до Assembly та машинного коду | [`labs/lab02-assembly`](labs/lab02-assembly) | `analyze.c` |
| 3 | Побудова програми, ELF та організація пам'яті | [`labs/lab03-build-elf-memory`](labs/lab03-build-elf-memory) | `memory_map.c` |
| 4 | Процеси, системні виклики, fork / exec / wait | [`labs/lab04-processes`](labs/lab04-processes) | `process_runner.c` |
| 5 | Потоки, race conditions та mutex | [`labs/lab05-threads`](labs/lab05-threads) | `parallel_sum.c` |
| 6 | Віртуальна пам'ять, file descriptors та I/O | [`labs/lab06-memory-io`](labs/lab06-memory-io) | `file_copy.c` |
| 7 | Pipes, redirection, signals та mini-shell | [`labs/lab07-ipc-shell`](labs/lab07-ipc-shell) | `mini_shell.c` |

У кожному каталозі є `README.md` з результатами експериментів, відповідями на контрольні питання та висновком.

Середовище: Ubuntu 24.04 LTS, x86_64, GCC 13.3.0, binutils 2.42, strace.

Збирання будь-якої програми:

```bash
gcc -Wall -Wextra program.c -o program            # Lab 1–4, 6, 7
gcc -Wall -Wextra -pthread program.c -o program   # Lab 5
```

Виконувані файли, `.o`/`.i`/`.s` та згенеровані тестові файли не комітяться (див. `.gitignore`).
