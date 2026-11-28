# Coursework
HTTP/WebSocket сервер на C++20 для індексації та пошуку книг за допомогою наданого запиту. Сервер будує інвертований індекс у кілька потоків, а пошуковий запит розширюється за допомогою LLM через Ollama.

## Вимоги
- Linux (використовуються POSIX-сокети).
- Компілятор з підтримкою C++20.
- CMake 3.16+
- Ollama з моделлю "hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0".

## Збирання та запуск через Docker Compose
1. Виконайте:
```
$: docker compose up --build
```

Compose піднімає два сервіси в режимі `network_mode: host`:
- `search` - збирається з `Dockerfile`.
- `ollama` - запускає `ollama serve` і автоматично завантажує модель.

2. Відкрийте <http://127.0.0.1:5000/>.

## Запуск без Docker
1. Завантажте файли "simdjson.h" та "simdjson.cpp" з "https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.h" та "https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.cpp" та покладіть їх у папку проекту.

2. Далі виконайте команди:
```
$: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
$: cmake --build build -j
```

3. Запустіть Ollama і завантажте модель:
```
$: ollama serve 
$: ollama pull hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0
```

4. Запустіть сервер з папки проекту:
```
$: cp ./build/server .
$: ./server
```

5. Відкрийте <http://127.0.0.1:5000/>.

## Змінні оточення
| Змінна | За замовчуванням | Опис |
|---|---|---|
| `BOOK_SEARCH_LISTEN_ADDRESS` | `127.0.0.1` | адреса, яку слухає сервер |
| `BOOK_SEARCH_LISTEN_PORT` | `5000` | порт сервера |
| `BOOK_SEARCH_STOP_WORDS_FILE` | `./stop_words.txt` | шлях до файлу стоп-слів |
| `BOOK_SEARCH_OLLAMA_HOST` | `127.0.0.1` | адреса Ollama (лише IPv4-адреса, не доменне ім'я) |
| `BOOK_SEARCH_OLLAMA_PORT` | `11434` | порт Ollama |
| `BOOK_SEARCH_OLLAMA_MODEL` | `hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0` | модель для розширення запиту |

## Шлях до датасету
Розташування прикладу датасету в репозиторії в каталозі: `/Data`. 

Шлях до датасету можна вказати за допомогою змінної `BOOK_SEARCH_DATA_PATH`. За замовчуванням використовується датасет з каталогу `/Data`.

## Формат датасету
Кожен файл датасету є окремою книгою у текстовому форматі: перший рядок - назва книги, другий - автор, третій - рік написання, четвертий - кількість сторінок, усе інше - це сам текст книги.

## Вимоги до назв файлів датасету
Назва кожного файлу у датасеті має складатися з 7 цифр та розширення ".txt" без літер та зайвих символів.

## Використання через командний рядок (CLI)
./build/client 127.0.0.1:5000 "query"
