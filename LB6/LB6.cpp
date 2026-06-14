#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <windows.h>
#include <conio.h>


unsigned long CalculateDJB2Hash(const char* str, size_t length) {
    unsigned long hash = 5381;
    for (size_t i = 0; i < length; ++i) {
        hash = ((hash << 5) + hash) + str[i];
    }
    return hash;
}

bool IsPasswordStrong(const char* password, size_t length) {
    if (length < 8) return false;
    bool hasUpper = false, hasLower = false, hasDigit = false;
    for (size_t i = 0; i < length; ++i) {
        if (isupper(password[i])) hasUpper = true;
        if (islower(password[i])) hasLower = true;
        if (isdigit(password[i])) hasDigit = true;
    }
    return hasUpper && hasLower && hasDigit;
}

void GetSecureInput(char* buffer, size_t maxSize, size_t& outLength) {
    std::string input = "";
    char ch;

    while (true) {
        ch = _getch(); 

        if (ch == 13 || ch == 10) { 
            break;
        }
        else if (ch == 8) { 
            if (!input.empty()) {
                input.pop_back();
            }
        }
        else if (ch >= 32 && ch <= 126) { 
            input.push_back(ch);
        }
    }

    std::cout << std::endl; 

    outLength = (input.length() < maxSize - 1) ? input.length() : maxSize - 1;
    memcpy(buffer, input.c_str(), outLength);
    buffer[outLength] = '\0';
}

unsigned long SetPassword() {
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    size_t pageSize = sysInfo.dwPageSize;

    char* secureBuffer = (char*)VirtualAlloc(NULL, pageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!secureBuffer) {
        std::cerr << "Помилка VirtualAlloc!" << std::endl;
        return 0;
    }

    if (!VirtualLock(secureBuffer, pageSize)) {
        std::cerr << "Помилка VirtualLock!" << std::endl;
        VirtualFree(secureBuffer, 0, MEM_RELEASE);
        return 0;
    }

    char* pass1 = secureBuffer;
    char* pass2 = secureBuffer + 512;
    size_t len1 = 0, len2 = 0;

    std::cout << "=== Встановлення нового пароля ===" << std::endl;
    std::cout << "Введіть пароль (мін. 8 символів, цифри, великі/малі літери): ";
    GetSecureInput(pass1, 512, len1);

    std::cout << "Введіть пароль повторно: ";
    GetSecureInput(pass2, 512, len2);

    unsigned long finalHash = 0;

    if (len1 == 0 || len2 == 0) {
        std::cout << "[Помилка] Пароль не може бути порожнім!" << std::endl;
    }
    else if (len1 != len2 || memcmp(pass1, pass2, len1) != 0) {
        std::cout << "[Помилка] Паролі не співпадають!" << std::endl;
    }
    else if (!IsPasswordStrong(pass1, len1)) {
        std::cout << "[Помилка] Пароль занадто слабкий!" << std::endl;
    }
    else {
        finalHash = CalculateDJB2Hash(pass1, len1);
        std::cout << "[Успіх] Пароль успішно встановлено і захешовано!" << std::endl;
    }

    SecureZeroMemory(secureBuffer, pageSize);
    VirtualUnlock(secureBuffer, pageSize);
    VirtualFree(secureBuffer, 0, MEM_RELEASE);

    return finalHash;
}

bool VerifyPassword(unsigned long correctHash) {
    if (correctHash == 0) return false;

    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    size_t pageSize = sysInfo.dwPageSize;

    char* secureBuffer = (char*)VirtualAlloc(NULL, pageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!secureBuffer) return false;

    if (!VirtualLock(secureBuffer, pageSize)) {
        VirtualFree(secureBuffer, 0, MEM_RELEASE);
        return false;
    }

    size_t len = 0;
    std::cout << "\n=== Перевірка пароля ===" << std::endl;
    std::cout << "Введіть ваш пароль для входу: ";
    GetSecureInput(secureBuffer, pageSize, len);

    unsigned long inputHash = CalculateDJB2Hash(secureBuffer, len);

    SecureZeroMemory(secureBuffer, pageSize);
    VirtualUnlock(secureBuffer, pageSize);
    VirtualFree(secureBuffer, 0, MEM_RELEASE);

    return (inputHash == correctHash);
}


class HeapStack {
private:
    struct Node {
        int data;
        Node* next;
    };

    HANDLE hHeap;
    Node* top;

public:
    HeapStack() {
        top = nullptr;
        hHeap = HeapCreate(HEAP_NO_SERIALIZE, 0, 0);
        if (!hHeap) {
            throw std::runtime_error("Не вдалося створити кучу!");
        }
    }

    ~HeapStack() {
        clear();
        if (hHeap) {
            HeapDestroy(hHeap);
        }
    }

    void push(int value) {
        Node* newNode = (Node*)HeapAlloc(hHeap, HEAP_ZERO_MEMORY, sizeof(Node));
        if (!newNode) {
            std::cerr << "Немає пам'яті в купі!" << std::endl;
            return;
        }
        newNode->data = value;
        newNode->next = top;
        top = newNode;
    }

    int pop() {
        if (isEmpty()) return -1;
        Node* temp = top;
        int poppedData = temp->data;
        top = top->next;
        HeapFree(hHeap, 0, temp);
        return poppedData;
    }

    bool isEmpty() const { return top == nullptr; }
    void clear() { while (!isEmpty()) pop(); }
};


struct CacheBlock {
    bool valid = false;
    unsigned long tag = 0;
    int lru_counter = 0;
};

class CacheSimulator {
private:
    static const int B = 64;
    static const int N = 4;
    static const int L = 128;

    std::vector<std::vector<CacheBlock>> cache;
    int global_counter;
    unsigned long hits;
    unsigned long misses;

public:
    CacheSimulator() : cache(L, std::vector<CacheBlock>(N)), global_counter(0), hits(0), misses(0) {}

    void accessMemory(unsigned long address) {
        global_counter++;
        unsigned long offset = address & 0x3F;
        unsigned long line = (address >> 6) & 0x7F;
        unsigned long tag = address >> 13;

        std::cout << "Адреса: 0x" << std::hex << address << std::dec
            << " -> Рядок: " << line
            << ", Тег: 0x" << std::hex << tag << std::dec;

        for (int i = 0; i < N; ++i) {
            if (cache[line][i].valid && cache[line][i].tag == tag) {
                hits++;
                cache[line][i].lru_counter = global_counter;
                std::cout << " [CACHE HIT] в блоці " << i << std::endl;
                return;
            }
        }

        misses++;
        std::cout << " [CACHE MISS]";

        int targetIndex = -1;
        int minLru = INT_MAX;

        for (int i = 0; i < N; ++i) {
            if (!cache[line][i].valid) {
                targetIndex = i;
                break;
            }
        }

        if (targetIndex == -1) {
            for (int i = 0; i < N; ++i) {
                if (cache[line][i].lru_counter < minLru) {
                    minLru = cache[line][i].lru_counter;
                    targetIndex = i;
                }
            }
            std::cout << " -> Витіснення блоку " << targetIndex << " за LRU";
        }

        cache[line][targetIndex].valid = true;
        cache[line][targetIndex].tag = tag;
        cache[line][targetIndex].lru_counter = global_counter;
        std::cout << " -> Завантажено в блок " << targetIndex << std::endl;
    }

    void printStats() const {
        double hitRate = (hits + misses == 0) ? 0 : (double)hits / (hits + misses) * 100;
        std::cout << "\n=== Статистика кешу ===" << std::endl;
        std::cout << "Hits: " << hits << " | Misses: " << misses << std::endl;
        std::cout << "Hit Rate: " << std::fixed << std::setprecision(2) << hitRate << "%" << std::endl;
    }
};


int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    unsigned long passwordHash = SetPassword();

    if (passwordHash != 0) {
        if (VerifyPassword(passwordHash)) {
            std::cout << "[Успіх] Доступ НАДАНО! Пароль вірний." << std::endl;
        }
        else {
            std::cout << "[Помилка] Доступ ЗАБОРОНЕНО! Невірний пароль." << std::endl;
        }
    }

    std::cout << "\nНатисніть БУДЬ-ЯКУ клавішу для переходу до Завдання 2..." << std::endl;
    _getch();

    std::cout << "\n=== Тестування Купи (Heap Stack) ===" << std::endl;
    try {
        HeapStack myStack;
        std::cout << "Додаємо елементи 10, 20, 30 у купу..." << std::endl;
        myStack.push(10);
        myStack.push(20);
        myStack.push(30);

        std::cout << "Вилучаємо зі стеку: " << myStack.pop() << std::endl;
        std::cout << "Вилучаємо зі стеку: " << myStack.pop() << std::endl;
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
    }

    std::cout << "\nНатисніть БУДЬ-ЯКУ клавішу для переходу до Завдання 3..." << std::endl;
    _getch();

    std::cout << "\n=== Тестування Емуляції Кешу та LRU ===" << std::endl;
    CacheSimulator sim;

    sim.accessMemory(0x1A40);
    sim.accessMemory(0x1A44);
    sim.accessMemory(0x1A40);
    sim.accessMemory(0x3A40);
    sim.accessMemory(0x5A40);
    sim.accessMemory(0x7A40);
    sim.accessMemory(0x9A40);

    sim.printStats();

    std::cout << "\nРоботу завершено. Натисніть БУДЬ-ЯКУ клавішу для виходу.";
    _getch();
    return 0;
}