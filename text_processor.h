#pragma once
#include <string>

// Обработка текста из файла: поиск предложений
// с максимальным количеством знаков пунктуации
// Поддерживается только английский текст (ASCII)
// Считаются символы: . , ; : ! ? " ' ( ) [ ] { } -
class TextProcessor {
private:
    static bool is_space(char c);
    static bool is_terminator(char c);
    static bool is_decimal_point(const std::string &text, size_t pos);
    static char matching_close(char open);
    static std::string trim_copy(const std::string &s);
    static bool is_punctuation(char c);
    static int count_punctuation(const std::string &sentence);
    static void append_sentence(std::string *&sentences, int &count, int &capacity,
                                const std::string &sentence);
public:
    static std::string load_text(std::string filepath);
    static std::string sentences_with_max_punctuation(std::string text);
    static std::string process_text(std::string filepath);
};
