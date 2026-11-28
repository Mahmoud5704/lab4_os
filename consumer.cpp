#include <fcntl.h>      // O_CREAT, O_EXCL, O_RDWR
#include <sys/mman.h>   // shm_open, mmap, PROT_READ, PROT_WRITE, MAP_SHARED
#include <unistd.h>     // ftruncate
#include <semaphore.h>  // sem_t, sem_open, sem_wait, sem_post, sem_init
#include <string.h>     // strcmp, memset
#include <stdio.h>      // printf
#include <stdlib.h>     // atoi
using namespace std;


struct makhzan_slot{
    char   name[11];
    double price;
    int    mliana;     
};

struct makhzan {
    sem_t mutex,empty,full,count_lock;
    int in,out;
    int usrs;
    makhzan_slot buffer[40];
};

struct item{
    char name[11];
    double prices[5];
    int avgDir;  // +1 up, -1 down, 0 none
    int count;   //in begeinig if we dont knot know how many real prices added there will be wrong in avg
};


void updateAndPrint(item* hist, makhzan_slot e) {
    double p = e.price;
    double oldavg=0,newavg=0,sum=0;
    printf("\033[1;1H");
    printf("+--------------------------------------+\n");   
    printf("| Currency      |  Price  |  AvgPrice  |\n"); 
    printf("+--------------------------------------+\n"); 
    for (int i = 0; i < 11; i++) {
        int c = hist[i].count;
        // you must know it nust be out of the condition "strcmp(e.name, hist[i].name"  
        // bec if others not updated or the producer dont touch them, so we already take them normally
        sum = 0;
        for (int j = 0; j < c; j++)
            sum += hist[i].prices[j];
        oldavg = 0;
        if (c > 0)
            oldavg = sum / c;
        newavg = oldavg; //this is very important bec to know after the commen code if there is new price added or not so newavg changed

        if (strcmp(e.name, hist[i].name) == 0) {
                sum = 0;
                if (c == 5) {
                    for (int j = 0; j < 4; j++) {
                        hist[i].prices[j] = hist[i].prices[j+1];
                        sum += hist[i].prices[j];
                    }
                    hist[i].prices[4] = p;
                    sum += p;
                    newavg = sum / 5;
                }
                else {
                    hist[i].prices[c] = p;
                    hist[i].count++;
                    for (int j = 0; j < hist[i].count; j++)
                        sum += hist[i].prices[j];
                    newavg = sum / hist[i].count;
                }
        }
        if (newavg > oldavg)      hist[i].avgDir = 1;
        else if (newavg < oldavg) hist[i].avgDir = -1;
        ////////////////////print///////////////////////
        int n = hist[i].count;
        double last = 0, before = 0;

        if (n > 0) last = hist[i].prices[n - 1];
        if (n > 1) before = hist[i].prices[n - 2];

        int row = i + 4;
        printf("\033[%d;1H| %-14s", row, hist[i].name);
        if (last > before)      printf("\033[%d;18H\e[32m%7.2f↑\e[0m", row, last);
        else if (last < before) printf("\033[%d;18H\e[31m%7.2f↓\e[0m", row, last);
        else                    printf("\033[%d;18H\e[36m%7.2f \e[0m", row, last);
        if (hist[i].avgDir > 0)      printf("\033[%d;29H\e[32m%7.2f↑\e[0m", row, newavg);
        else if (hist[i].avgDir < 0) printf("\033[%d;29H\e[31m%7.2f↓\e[0m", row, newavg);
        else                         printf("\033[%d;29H\e[36m%7.2f\e[0m", row, newavg);
        printf("\033[%d;17H|", row);
        printf("\033[%d;27H|", row);
        printf("\033[%d;40H|", row);
    }
        printf("\033[15;1H+--------------------------------------+\n");
        fflush(stdout);
       ////////////////////print///////////////////////

}


int main(int parameters_count, char* parameters[]) {
    int N = atoi(parameters[1]);
    if (N < 1 || N > 40){printf("N must be from 1 to 40 maximum\n"); return 0; } 
    sem_t* lock = sem_open("/shared_lock", O_CREAT, 0666, 1);
   
    sem_wait(lock);
    bool creator = true;
    int fd = shm_open("/shared_memo", O_CREAT | O_EXCL | O_RDWR, 0666);     // 0666 -> all can read and write
    if (fd < 0) {   
        creator = false;
        fd = shm_open("/shared_memo", O_RDWR, 0666);
    }
    ftruncate(fd,sizeof(makhzan));
    makhzan* shm = (makhzan*) mmap(NULL, sizeof(makhzan),PROT_READ | PROT_WRITE,MAP_SHARED, fd, 0);
    if (creator) {
        memset(shm, 0, sizeof(makhzan));
        sem_init(&shm->mutex, 1, 1);
        sem_init(&shm->empty, 1, N);
        sem_init(&shm->full, 1, 0);
        sem_init(&shm->count_lock, 1, 1);
    }
    sem_wait(&shm->count_lock);
    shm->usrs++;  
    sem_post(&shm->count_lock);
    sem_post(lock);
    item hist[11] = {{"ALUMINIUM"}, {"COPPER"}, {"COTTON"}, {"CRUDEOIL"}, {"GOLD"}, {"LEAD"},{"MENTHAOIL"}, {"NATURALGAS"}, {"NICKEL"}, {"SILVER"}, {"ZINC"}};//for my info "{ }" get ust the values inside struct

    /////////////////////critical///////////////////////
    printf("\033[2J\033[3J\033[H"); 
    updateAndPrint(hist, {});  
    while(true){
        sem_wait(&shm->full);                
        sem_wait(&shm->mutex);            
        makhzan_slot e;
        e = shm->buffer[shm->out];
        shm->out = (shm->out + 1) % N;
        sem_post(&shm->mutex);               
        sem_post(&shm->empty);       
        updateAndPrint(hist,e);
    }
    /////////////////////critical///////////////////////
}