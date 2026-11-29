#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <string>
#include <chrono>


std::mutex mtx;
std::condition_variable cv;

bool ready = false;
bool stopping = false;

struct Event {
    int id;
    std::string message;
};
Event* shared_data = nullptr;


void producer() {
    int event_counter = 1;

    while (true) {
        // Имитация времени на генерацию данных
        std::this_thread::sleep_for(std::chrono::milliseconds(400));

        std::unique_lock<std::mutex> lock(mtx);

        if (stopping) {
            break;
        }

        if (ready) {
            lock.unlock();
            continue;
        }

        Event* new_event = new Event{ event_counter++, "Полезная нагрузка" };

        shared_data = new_event;
        ready = true;

        std::cout << "[Поставщик] Событие #" << shared_data->id << " предоставлено\n";

        cv.notify_one();
    }
}

void consumer() {
    while (true) {
        std::unique_lock<std::mutex> lock(mtx);

        while (!ready && !stopping) {
            cv.wait(lock);
        }

        if (stopping && !ready) {
            break;
        }
        Event* data = shared_data;
        shared_data = nullptr;

        ready = false;

        std::cout << "[Потребитель] Событие получено: " << data->message
            << " (id=" << data->id << ")\n";

        delete data;
    }
}


int main() {
    setlocale(LC_ALL, "Russian");

    std::thread prod_thread(producer);
    std::thread cons_thread(consumer);

    std::this_thread::sleep_for(std::chrono::seconds(10));

    {
        std::lock_guard<std::mutex> lock(mtx);
        stopping = true;
        cv.notify_all();
    }

    prod_thread.join();
    cons_thread.join();

    return 0;
}