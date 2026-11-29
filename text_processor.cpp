#include "text_processor.h"
#include "order_exception.h"
#include <cctype>
#include <fstream>
#include <new>
#include <sstream>

namespace {
struct BracketFrame { // Группа = скобка + содержимое + закрывающая скобка
    char open;                  // Открывающая скобка
    char expected;              // Ожидаемая парная закрывающая
    size_t position;            // Позиция открытия в тексте
    bool at_sentence_start;     // Группа открылась в начале предложения
    bool ends_with_terminal;    // Конец группы содержит терминальный знак . ! ?
};
}

// Пробельный символ
bool TextProcessor::is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Знак, который может завершить предложение
bool TextProcessor::is_terminator(char c) {
    return c == '.' || c == '!' || c == '?';
}

// Точка между двумя цифрами - часть числа, а не конец предложения
bool TextProcessor::is_decimal_point(const std::string &text, size_t pos) {
    if (pos == 0 || pos + 1 >= text.size()) return false;
    if (text[pos] != '.') return false;
    return std::isdigit(static_cast<unsigned char>(text[pos - 1])) &&
           std::isdigit(static_cast<unsigned char>(text[pos + 1]));
}

// Возвращает соотвествующую закрывающую скобку
char TextProcessor::matching_close(char open) {
    if (open == '(') return ')';
    if (open == '[') return ']';
    return '}';
}

// Убирает пробельные символы по краям строки
std::string TextProcessor::trim_copy(const std::string &s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Знаки пунктуации
bool TextProcessor::is_punctuation(char c) {
    static const std::string PUNCTUATION = ".,;:!?\"-'()[]{}";
    return PUNCTUATION.find(c) != std::string::npos;
}

// Подсчёт знаков пунктуации
int TextProcessor::count_punctuation(const std::string &sentence) {
    int count = 0;
    for (char c : sentence) {
        if (is_punctuation(c)) count++;
    }
    return count;
}

// Добавление предложения в динамический массив
void TextProcessor::append_sentence(std::string *&sentences, int &count, int &capacity,
                                    const std::string &sentence) {
    if (count == capacity) {
        int new_capacity = (capacity == 0) ? 8 : capacity * 2; // Новая вместимость
        std::string *new_sentences = new std::string[new_capacity]; // Расширенный массив
        try {
            for (int i = 0; i < count; i++) { // Переносим уже найденные предложения
                new_sentences[i] = sentences[i];
            }
        }
        catch (...) {
            delete[] new_sentences;
            throw;
        }
        delete[] sentences;
        sentences = new_sentences;
        capacity = new_capacity;
    }
    sentences[count] = sentence;
    count++;
}

std::string TextProcessor::load_text(std::string filepath) {
    if (filepath.find_first_not_of(" \t\r\n") == std::string::npos) {
        throw OrderException("File path must not be empty");
    }

    std::ifstream file(filepath.c_str());
    if (!file.is_open()) {
        throw OrderException("Failed to open text file \"" + filepath + "\" for reading");
    }

    try {
        std::ostringstream buffer; // Накопитель содержимого файла
        buffer << file.rdbuf();
        if (file.bad()) {
            throw OrderException("Failed to read text file \"" + filepath + "\"");
        }
        std::string text = buffer.str(); // Всё содержимое файла одной строкой

        // Считаем, что файл содержит только английский текст в ASCII.
        // Проверка кодировки не выполняется: не-ASCII символы просто
        // не будут распознаны как пунктуация.
        return text;
    }
    catch (std::bad_alloc&) {
        throw OrderException("Not enough memory to read text file \"" + filepath + "\"");
    }
}

std::string TextProcessor::sentences_with_max_punctuation(std::string text) {
    std::string *sentences = NULL; // Найденные предложения
    int count = 0;                 // Сколько предложений уже добавлено
    int capacity = 0;              // Сколько помещается без расширения массива

    BracketFrame *stack = NULL;    // Стек открытых скобок
    int stack_size = 0;            // Текущая глубина вложенности скобок
    int stack_capacity = 0;        // Вместимость стека без расширения

    try {
        // Правила разбора текста:
        // 1. . ! ? завершают предложение только вне скобок.
        //    Группы "..." "?!" "!!!" остаются одним предложением.
        // 2. Скобки () [] {} проверяются стеком: последовательность должна
        //    быть правильной, иначе выбрасывается OrderException.
        // 3. Скобочная группа в начале предложения, последний значимый
        //    символ которой . ! ?, сама является предложением и
        //    заканчивается на закрывающей скобке.
        // 4. В остальных случаях скобочная группа - часть предложения,
        //    а разделяющий знак должен стоять после закрывающей скобки.
        // 5. Точка между двумя цифрами не завершает предложение (3.14).

        std::string current;
        size_t i = 0;

        while (i < text.size()) {
            char c = text[i];

            if (is_terminator(c) && !is_decimal_point(text, i)) {
                // Терминальная группа: . ! ? подряд
                do {
                    current += text[i];
                    i++;
                } while (i < text.size() && is_terminator(text[i]));

                // Кавычка сразу после терминальной группы относится
                // к этому же предложению
                while (i < text.size() && (text[i] == '"' || text[i] == '\'')) {
                    current += text[i];
                    i++;
                }

                if (stack_size == 0) {
                    std::string sentence = trim_copy(current);
                    if (!sentence.empty()) {
                        append_sentence(sentences, count, capacity, sentence);
                    }
                    current.clear();
                }
                else {
                    // Внутри скобок знак только отмечает конец содержимого,
                    // но не завершает внешнее предложение
                    stack[stack_size - 1].ends_with_terminal = true;
                }
                continue;
            }

            if (c == '(' || c == '[' || c == '{') {
                if (stack_size > 0) {
                    // Вложенная группа становится последним значимым
                    // содержимым родительской скобки
                    stack[stack_size - 1].ends_with_terminal = false;
                }

                if (stack_size == stack_capacity) {
                    // Расширяем стек: новая вместимость и перенос открытых скобок
                    int new_capacity = (stack_capacity == 0) ? 8 : stack_capacity * 2;
                    BracketFrame *new_stack = new BracketFrame[new_capacity];
                    for (int j = 0; j < stack_size; j++) {
                        new_stack[j] = stack[j];
                    }
                    delete[] stack;
                    stack = new_stack;
                    stack_capacity = new_capacity;
                }

                BracketFrame frame; // Описание новой открытой скобки
                frame.open = c;
                frame.expected = matching_close(c);
                frame.position = i;
                frame.at_sentence_start =
                    stack_size == 0 &&
                    current.find_first_not_of(" \t\r\n") == std::string::npos;
                frame.ends_with_terminal = false;
                stack[stack_size] = frame;
                stack_size++;

                current += c;
                i++;
                continue;
            }

            if (c == ')' || c == ']' || c == '}') {
                if (stack_size == 0) {
                    throw OrderException("Unmatched closing bracket '" +
                                         std::string(1, c) + "' at position " +
                                         std::to_string(i + 1));
                }

                BracketFrame frame = stack[stack_size - 1]; // Закрываемая скобка
                if (frame.expected != c) {
                    throw OrderException("Mismatched brackets: expected '" +
                                         std::string(1, frame.expected) + "' but found '" +
                                         std::string(1, c) + "' at position " +
                                         std::to_string(i + 1));
                }

                bool ends_sentence = frame.at_sentence_start && frame.ends_with_terminal;

                if (ends_sentence) {
                    while (!current.empty() && is_space(current[current.size() - 1])) {
                        current.erase(current.size() - 1);
                    }
                }

                current += c;
                stack_size--;

                if (ends_sentence) {
                    std::string sentence = trim_copy(current);
                    if (!sentence.empty()) {
                        append_sentence(sentences, count, capacity, sentence);
                    }
                    current.clear();
                }
                else if (stack_size > 0) {
                    // Состояние вложенной группы переходит к родительской
                    stack[stack_size - 1].ends_with_terminal = frame.ends_with_terminal;
                }

                i++;
                continue;
            }

            // Любой другой значимый символ отменяет признак
            // "содержимое закончилось терминальным знаком"
            if (stack_size > 0 && !is_space(c)) {
                stack[stack_size - 1].ends_with_terminal = false;
            }
            current += c;
            i++;
        }

        if (stack_size > 0) {
            BracketFrame frame = stack[stack_size - 1]; // Последняя незакрытая скобка
            throw OrderException("Unclosed bracket '" + std::string(1, frame.open) +
                                 "' at position " + std::to_string(frame.position + 1));
        }

        std::string last = trim_copy(current);
        if (!last.empty()) {
            append_sentence(sentences, count, capacity, last);
        }

        if (count == 0) {
            throw OrderException("Text contains no sentences");
        }

        int max_count = count_punctuation(sentences[0]);
        for (int i = 1; i < count; i++) {
            int marks = count_punctuation(sentences[i]);
            if (marks > max_count) max_count = marks;
        }

        std::ostringstream os; // Буфер для формирования ответа
        os << "Sentences with the maximum number of punctuation marks (" << max_count << "):\n";
        int number = 0;
        for (int i = 0; i < count; i++) {
            if (count_punctuation(sentences[i]) == max_count) {
                number++;
                os << number << ". " << sentences[i] << "\n";
            }
        }

        std::string result = os.str();
        delete[] sentences;
        delete[] stack;
        return result;
    }
    catch (std::bad_alloc&) {
        delete[] sentences;
        delete[] stack;
        throw OrderException("Not enough memory to process text");
    }
    catch (...) {
        delete[] sentences;
        delete[] stack;
        throw;
    }
}

std::string TextProcessor::process_text(std::string filepath) {
    return sentences_with_max_punctuation(load_text(filepath));
}
