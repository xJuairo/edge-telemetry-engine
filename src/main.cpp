#include <iostream>
#include <array>
#include <atomic>
#include <thread>
#include <mutex>
#include <unordered_set>
#include <string>

// Dependencias de red y web
#define ASIO_STANDALONE
#include <asio.hpp>
#include "crow.h"

template <typename T, size_t Capacity>
class LockFreeRingBuffer {
    std::array<T, Capacity> buffer;
    alignas(64) std::atomic<size_t> head{0};
    alignas(64) std::atomic<size_t> tail{0};
public:
    bool push(const T& item) {
        size_t current_head = head.load(std::memory_order_relaxed);
        size_t next_head = (current_head + 1) % Capacity;
        if (next_head == tail.load(std::memory_order_acquire)) return false;
        buffer[current_head] = item;
        head.store(next_head, std::memory_order_release);
        return true;
    }
    bool pop(T& item) {
        size_t current_tail = tail.load(std::memory_order_relaxed);
        if (current_tail == head.load(std::memory_order_acquire)) return false;
        item = buffer[current_tail];
        tail.store((current_tail + 1) % Capacity, std::memory_order_release);
        return true;
    }
};

class EMADetector {
private:
    float media = 0.0f;
    float varianza = 0.0f;
    float alpha = 0.01f; 
    std::size_t muestras_procesadas = 0;
    const std::size_t PERIODO_CALENTAMIENTO = 100;
public:
    bool procesar_y_detectar(float valor_actual, float& z_score_out) {
        muestras_procesadas++;
        if (muestras_procesadas == 1) {
            media = valor_actual;
            varianza = 0.0f;
            z_score_out = 0.0f;
            return false;
        }
        float desviacion = std::sqrt(varianza);
        if (desviacion < 0.0001f) desviacion = 0.0001f;
        z_score_out = std::abs((valor_actual - media) / desviacion);
        float diferencia = valor_actual - media;
        media = media + alpha * diferencia;
        varianza = (1.0f - alpha) * (varianza + alpha * diferencia * diferencia);
        if (muestras_procesadas < PERIODO_CALENTAMIENTO) return false;
        return z_score_out > 3.0f;
    }
};

struct Evento {
    std::size_t id;
    float temperatura; 
};

// ==========================================
// NUEVO: Estado global para el Servidor Web
// ==========================================
std::mutex mtx_conexiones;
std::unordered_set<crow::websocket::connection*> clientes_conectados;

int main() {
    std::cout << "[+] Iniciando Nodo Edge C++ con WebSockets...\n";

    auto queue = std::make_unique<LockFreeRingBuffer<Evento, 8192>>();
    std::atomic<bool> motor_corriendo{true};

    // --- HILO SERVIDOR WEB (Puerto 3000) ---
    std::thread servidor_web([&]() {
        crow::SimpleApp app;
        app.loglevel(crow::LogLevel::Warning); // Para que no sature la consola

        // Definimos la ruta del WebSocket
        CROW_WEBSOCKET_ROUTE(app, "/alertas")
            .onopen([&](crow::websocket::connection& conn) {
                std::lock_guard<std::mutex> lock(mtx_conexiones);
                clientes_conectados.insert(&conn);
                std::cout << "[Web] Cliente conectado al Dashboard.\n";
            })
            .onclose([&](crow::websocket::connection& conn, const std::string& reason) {
                std::lock_guard<std::mutex> lock(mtx_conexiones);
                clientes_conectados.erase(&conn);
                std::cout << "[Web] Cliente desconectado.\n";
            });

        app.port(8080).multithreaded().run();
    });

    // --- HILO CONSUMIDOR (El Cerebro IA) ---
    std::thread consumidor([&]() {
        Evento ev;
        EMADetector detector;
        
        while (motor_corriendo) {
            if (queue->pop(ev)) {
                float z_score;
                bool es_anomalia = detector.procesar_y_detectar(ev.temperatura, z_score);

                if (es_anomalia) {
                    // Imprimimos en consola local
                    std::cout << "[!] ANOMALIA: Ev " << ev.id << " | " << ev.temperatura << "C\n";

                    // Construimos un JSON manual ultra rápido
                    std::string payload = "{\"evento_id\": " + std::to_string(ev.id) + 
                                          ", \"temperatura\": " + std::to_string(ev.temperatura) + 
                                          ", \"z_score\": " + std::to_string(z_score) + "}";

                    // Hacemos Broadcast a todos los dashboards conectados
                    std::lock_guard<std::mutex> lock(mtx_conexiones);
                    for (auto* cliente : clientes_conectados) {
                        cliente->send_text(payload);
                    }
                }
            }
        }
    });
// --- HILO PRODUCTOR (Simulador de Telemetría) ---
    std::thread productor([&]() {
        float temp_base = 50.0f;
        std::size_t contador_eventos = 0;

        while (motor_corriendo) {
            float temp_actual = temp_base + ((rand() % 200 - 100) / 100.0f); 
            
            // Forzar una falla cada 200 eventos
            if (contador_eventos % 200 == 0 && contador_eventos > 0) {
                temp_actual = 120.0f; 
            }

            Evento nuevo_evento{contador_eventos++, temp_actual};
            while (!queue->push(nuevo_evento)) {} 
            
            // Pausa explícita de 10 milisegundos reales
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    });

    std::cin.get();
    motor_corriendo = false;
    // (Nota: Crow maneja su propio ciclo de vida, forzaremos cierre al salir)
    exit(0); 
}
