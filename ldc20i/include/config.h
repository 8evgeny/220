// Параметры связи, защит излучения и лога. После правки пересобрать проект.
#pragma once

#include <cstdint>

namespace cfg {

// Связь
constexpr int kBaudRate = 115200;            // 8N1
constexpr int kReplyTimeoutMs = 1200;        // ожидание ответа; плата сама шлёт пакет раз в секунду

// Лазер
constexpr double kMaxFrequencyHz = 31.0;     // выше прибор сам ограничивает до 31 Гц
constexpr uint8_t kLdReadyCode = 3;          // код "лазерный диод готов"

// Защиты излучения
constexpr const char *kConfirmWord = "fire"; // слово подтверждения для "emit on"
constexpr int kConfirmTimeoutSeconds = 10;   // время на ввод подтверждения
constexpr int kEmitMaxSeconds = 3;           // автоматическое выключение излучения
constexpr int kReadyWaitSeconds = 60;        // сколько ждать готовности диода перед выстрелом
constexpr int kReadDelayMs = 600;            // пауза между импульсом и чтением дальности (raw живёт около 1 с)

// Лог
constexpr bool kLogEnabled = true;
constexpr const char *kLogDir = "logs";

}
