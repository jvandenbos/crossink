#pragma once
#include <memory>
#include <mutex>
using SemaphoreHandle_t = std::shared_ptr<std::mutex>;
constexpr int portMAX_DELAY = -1;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return std::make_shared<std::mutex>(); }
inline void xSemaphoreTake(SemaphoreHandle_t mutex, int) { mutex->lock(); }
inline void xSemaphoreGive(SemaphoreHandle_t mutex) { mutex->unlock(); }
