# Coursework
HTTP/WebSocket сервер на C++20 для індексації та пошуку книг за допомогою наданого запиту. Сервер будує інвертований індекс у кілька потоків, а пошуковий запит розширюється за допомогою LLM через Ollama.

## Вимоги
- Linux (використовуються POSIX-сокети).
- Компілятор з підтримкою C++20.
- CMake 3.16+
- Ollama з моделлю "hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0".

## Збирання
1. Завантажте файли "simdjson.h" та "simdjson.cpp" з "https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.h" та "https://github.com/simdjson/simdjson/blob/master/singleheader/simdjson.cpp" та покладіть їх у папку проекту.

2. Далі виконайте команди:
```
$: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
$: cmake --build build -j
```

Результат: `build/Coursework` та `build/Client`.

## Запуск без Docker
1. Запустіть Ollama і завантажте модель:
```
$: ollama serve 
$: ollama pull hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0
```

2. Запустіть сервер з папки проекту:
```
$: cp ./build/Coursework .
$: ./Coursework
```

3. Відкрийте <http://127.0.0.1:5000/>.

## Запуск через Docker Compose
1. 
```
$: docker compose up
```

Compose піднімає два сервіси в режимі `network_mode: host`:
- `search` — збирається з `Dockerfile` (копіює `build/Coursework`, `stop_words.txt`, `index.html` у `/app`);
- `ollama` — запускає `ollama serve` і автоматично завантажує модель (перший старт може тривати довго; том `ollama` зберігає завантажену модель).

2. Відкрийте <http://127.0.0.1:5000/>.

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
Файл датасету передається в запиті `POST /api/index` (через веб-інтерфейс або `curl`) і повністю завантажується в пам'ять.

Розташування прикладу датасету в репозиторії: `Data/example_books.json`.

Через curl:
```
curl -F "file=@Data/example_books.json" -F "threads=8" http://127.0.0.1:5000/api/index
```

Через веб-інтерфейс: необхіддно відкрити <http://127.0.0.1:5000/>, у блоці **Build index** обрати файл, вказати кількість потоків і натиснути **Upload**. Індекс зберігається лише в пам'яті, тому після перезапуску сервера датасет потрібно завантажити знову.

## Формат датасету
JSON-файл з масивом у полі `array`:

```json
{
  "array": [
    {
      "title": "Назва",
      "author": "Автор",
      "year": 1925,
      "page_count": 218,
      "full_text": "Повний текст книги..."
    }
  ]
}
```

`year` і `page_count` — числа, інші поля — рядки.

## Використання через командний рядок (CLI)
./Client 127.0.0.1:5000 "query"
