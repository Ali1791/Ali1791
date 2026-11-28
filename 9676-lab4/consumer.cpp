#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <cerrno>
#include <sys/stat.h>
#include <chrono>
#include <thread>

using namespace std;

#define SHM_NAME "/lab_shared_memory"
#define MUTEX_NAME "/lab_mutex"
#define EMPTY_NAME "/lab_empty"
#define FULL_NAME "/lab_full"


struct PriceEntry {
char commodity[11];
double price;
};

struct SharedBuffer {
int in;
int out;
int capacity;
};

enum commodityType
{
ALUMINIUM,
COPPER,
COTTON,
CRUDEOIL,
GOLD,
LEAD,
MENTHAOIL,
NATURALGAS,
NICKEL,
SILVER,
ZINC,
COMMODITY_COUNT
};

struct Commodity
{
const char *name;
double prices[5];
int count;
int next;
double currentPrice;
double previousPrice;
double average;
double previousAverage;
};

void updateCommodity(Commodity &commodity, double price)
{
    commodity.previousPrice = commodity.currentPrice;
    commodity.previousAverage = commodity.average;
    commodity.currentPrice = price;
    commodity.prices[commodity.next] = price;
    commodity.next = (commodity.next + 1) % 5;
    if (commodity.count < 5)
    {
        commodity.count++;
    }
    double sum = 0;
    for (int i = 0; i < commodity.count; i++)
    {
        sum += commodity.prices[i];
    }
    commodity.average = sum / commodity.count;
}

void displayCommodities(Commodity commodities[])
{
    static bool first = true;
    if (first) { 
        printf("\e[1;1H\e[2J");
        first = false;
    }
    printf("\033[1;1H");

    cout << "+----------------+-------------+-------------+\n";
    cout << "| Currency       | Price       | AvgPrice    |\n";
    cout << "+----------------+-------------+-------------+\n";

    for (int i = 0; i < COMMODITY_COUNT; i++)
    {
        cout << "| "
            << left << setw(14) << commodities[i].name
            << " | "
            << right << fixed << setprecision(2);

        if (commodities[i].count == 0)
        {
            cout << "\033[34m" << setw(9) << 0.00 << "\033[0m  ";
        }
        else
        {
            if (commodities[i].currentPrice > commodities[i].previousPrice)
                cout << "\033[32m" << setw(9) << commodities[i].currentPrice << " ↑" << "\033[0m";
            else if (commodities[i].currentPrice < commodities[i].previousPrice)
                cout << "\033[31m" << setw(9) << commodities[i].currentPrice << " ↓" << "\033[0m";
            else
                cout << "\033[0m" << setw(9) << commodities[i].currentPrice << "  ";
        }

        cout << " | ";

        if (commodities[i].count == 0)
        {
            cout << "\033[34m" << setw(9) << 0.00 << "\033[0m  ";
        }
        else
        {
            if (commodities[i].average > commodities[i].previousAverage)
                cout << "\033[32m" << setw(9) << commodities[i].average << " ↑" << "\033[0m";
            else if (commodities[i].average < commodities[i].previousAverage)
                cout << "\033[31m" << setw(9) << commodities[i].average << " ↓" << "\033[0m";
            else
                cout << "\033[0m" << setw(9) << commodities[i].average << "  ";
        }

        cout << " |\n";
    }

    cout << "+----------------+-------------+-------------+\n";
    cout << flush;
}
#include <csignal>

bool running = true;

void handleSignal(int sig)
{
    running = false;
}
int main(int argc, char *argv[])
{
signal(SIGINT, handleSignal);
// Check arguments
if (argc != 2) 
{
    cout << "Usage: ./consumer <N>" << endl;
    return 1;
}
int N = atoi(argv[1]);
if (N <= 0) 
{
    cout << "Buffer size must be positive" << endl;
    return 1;
}

// Create shared memory
int shm_fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0666);
bool first = true;

if (shm_fd == -1 && errno == EEXIST)
{
    first = false;
    shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
}

if (shm_fd == -1)
{
    perror("shm_open");
    return 1;
}
// Calculate shared memory size
size_t shm_size = sizeof(SharedBuffer) + N * sizeof(PriceEntry);
if (first)
{
    if (ftruncate(shm_fd, shm_size) == -1)
    {
        perror("ftruncate");
        return 1;
    }
}
// Map shared memory
SharedBuffer *sharedData = (SharedBuffer *)mmap(NULL, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
if (sharedData == MAP_FAILED) 
{
    perror("mmap");
    return 1;
}
close(shm_fd);
// Initialize buffer
if (first)
{
    sharedData->in = 0;
    sharedData->out = 0;
    sharedData->capacity = N;
}
// Create semaphores
sem_t *mutex = sem_open(MUTEX_NAME, O_CREAT, 0666, 1);
if (mutex == SEM_FAILED) 
{
    perror("sem_open mutex");
    munmap(sharedData, shm_size);
    return 1;
}
sem_t *empty = sem_open(EMPTY_NAME, O_CREAT, 0666, N);
if (empty == SEM_FAILED) 
{
    perror("sem_open empty");
    sem_close(mutex);
    munmap(sharedData, shm_size);
    return 1;
}
sem_t *full = sem_open(FULL_NAME, O_CREAT, 0666, 0);
if (full == SEM_FAILED) 
{
    perror("sem_open full");
    sem_close(empty);
    sem_close(mutex);
    munmap(sharedData, shm_size);
    return 1;
}
// Get buffer entries
PriceEntry *entries = (PriceEntry *)(sharedData + 1);
// Initialize commodities
Commodity commodities[COMMODITY_COUNT] =
{
    {"ALUMINIUM"},
    {"COPPER"},
    {"COTTON"},
    {"CRUDEOIL"},
    {"GOLD"},
    {"LEAD"},
    {"MENTHAOIL"},
    {"NATURALGAS"},
    {"NICKEL"},
    {"SILVER"},
    {"ZINC"}
};
// Display initial values
displayCommodities(commodities);
while(running)
{
    while (running && sem_trywait(full) == -1)
    {
        if (errno == EAGAIN)
            this_thread::sleep_for(chrono::milliseconds(100));
    }
    if (!running)
        break;
sem_wait(mutex);
// Read item from shared buffer
    PriceEntry item = entries[sharedData->out];
// Move to next position
    sharedData->out = (sharedData->out + 1) % N;
    sem_post(mutex);
    sem_post(empty);
    // Update commodity
    for (int i = 0; i < COMMODITY_COUNT; i++)
    {
        if (strcmp(item.commodity, commodities[i].name) == 0)
        {
            updateCommodity(commodities[i], item.price);
            break;
        }
    }
    displayCommodities(commodities);
}
cout << "\nCleaning up...\n";
sem_close(mutex);
sem_close(empty);
sem_close(full);
munmap(sharedData, shm_size);
return 0;
}
