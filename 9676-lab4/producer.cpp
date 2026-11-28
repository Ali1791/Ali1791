#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <random>
#include <chrono>
#include <thread>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <time.h>
#include <cerrno>
#include <sys/stat.h>
#include <chrono>
using namespace std;

#define SHM_NAME "/lab_shared_memory"
#define MUTEX_NAME "/lab_mutex"
#define EMPTY_NAME "/lab_empty"
#define FULL_NAME "/lab_full"

struct PriceEntry 
{
    char commodity[11];
    double price;
};
struct SharedBuffer
{
    int in;
    int out;
    int capacity;
};

string getTime()
{
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    time_t now = ts.tv_sec;
    tm *timeInfo = localtime(&now);
    char buffer[40];
    strftime(buffer, sizeof(buffer), "%m/%d/%Y %H:%M:%S", timeInfo);
    int milliseconds = ts.tv_nsec / 1000000;
    char ms[4];
    snprintf(ms, sizeof(ms), "%03d", milliseconds);
    return string(buffer) + "." + ms;
}
#include <csignal>

bool running = true;
void handleSignal(int sig)
{
    running = false;
}
int main(int argc,char*argv[]) {
signal(SIGINT, handleSignal);
signal(SIGTERM, handleSignal);
//chech arguments
if(argc !=6)
{
    fprintf(stderr,"Wrong arguments \n");
    fprintf(stderr,"./producer <commodity> <mean> <stddev> <T> <N> \n");
    return 1;
}
char commodity[11];

if(strlen(argv[1])==0 ||strlen(argv[1])>10)
{
    fprintf(stderr,"Error: commodity name must be 1-10 characters \n");
    return 1;
}
strcpy(commodity,argv[1]);
    
double mean = atof(argv[2]);
double stddev = atof(argv[3]);
if (stddev <= 0) 
{
    fprintf(stderr, "Error: invalid standard deviation\n");
    return 1;
}

int T =atoi(argv[4]);
int N=atoi(argv[5]);
if (T <= 0 || N <= 0) 
{
    fprintf(stderr, "Error: T and N must be positive\n");
    return 1;
}

// open shared memory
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
size_t shm_size =sizeof(SharedBuffer) + N * sizeof(PriceEntry);

// Set the size of the shared memory object
if (first)
{
    if (ftruncate(shm_fd, shm_size) == -1)
    {
        perror("ftruncate");
        return 1;
    }
}

//Map the shared memory object into this process's virtual address space
SharedBuffer *sharedData = (SharedBuffer *)mmap(NULL, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
if (sharedData == MAP_FAILED)
{
    perror("mmap failed");
    exit(1);
}
close(shm_fd);

if (first)
{
    sharedData->in = 0;
    sharedData->out = 0;
    sharedData->capacity = N;
}
PriceEntry* entries =(PriceEntry*)(sharedData+1);
// Open semaphores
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
// Random number generator
default_random_engine generator(chrono::system_clock::now().time_since_epoch().count());
normal_distribution<double> distribution(mean,stddev);

while(running)
{
    // Generate new price
    double price=distribution(generator);

    fprintf(stderr, "[%s] %s: generating a new value %.2f\n" ,getTime().c_str(),commodity,price);    
    
    while (running && sem_trywait(empty) == -1)
    {
        if (errno == EAGAIN)
            this_thread::sleep_for(chrono::milliseconds(100));
    }
    if (!running)
        break;
    fprintf(stderr,"[%s] %s:trying to get mutex on shared buffer\n", getTime().c_str(),commodity);
    sem_wait(mutex);

    //put price in buffer
    strcpy(entries[sharedData->in].commodity, commodity);
    entries[sharedData->in].price = price;
    fprintf(stderr, "[%s] %s: placing %.2f on shared buffer \n", getTime().c_str(), commodity, price);

    // Move to next position
    sharedData->in = (sharedData->in + 1) % N;

    sem_post(mutex);

    // Tell consumer that there is a new item
    sem_post(full);

    //sleep
    fprintf(stderr, "[%s] %s: sleeping for %d ms\n", getTime().c_str(), commodity, T);
    this_thread::sleep_for(chrono::milliseconds(T));
}

cout << "\nCleaning up...\n";
sem_close(mutex);
sem_close(empty);
sem_close(full);
munmap(sharedData, shm_size);
    return 0;
}
