#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#define GLOBAL_KEY 0x12345
#define MAX_TEXT 512
#define MAX_NAME 64
#define MAX_ROOM 64

#define TYPE_JOIN 1L
#define TYPE_EXIT 2L
#define ROOM_MSG  1L

typedef struct {
    long mtype;
    pid_t pid;
    char name[MAX_NAME];
    char room[MAX_ROOM];
    char text[MAX_TEXT];   
} message_t;

static int  g_qid = -1;      
static int  room_qid = -1;    
static key_t rkey = 0;      
static char myname[MAX_NAME];
static char current_room[MAX_ROOM];
static pid_t mypid, reader_pid = -1;

static void s_copy(char *dst, size_t dsz, const char *src) {
    if (!dst || dsz == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    (void)snprintf(dst, dsz, "%s", src);
}

static void cleanup(int s){
    if (g_qid != -1) {
        message_t m = { .mtype = TYPE_EXIT, .pid = mypid };
        s_copy(m.name, sizeof(m.name), myname);
        s_copy(m.room, sizeof(m.room), current_room);
        msgsnd(g_qid, &m, sizeof(m)-sizeof(long), 0);
    }
    if (reader_pid > 0) kill(reader_pid, SIGTERM);
    if (s) { printf("\n"); _exit(0); }
}

static void reader_loop(void){
    message_t m;
    for (;;) {
        if (msgrcv(room_qid, &m, sizeof(m)-sizeof(long), (long)mypid, 0) > 0) {
            printf("%s@%s: %s", m.name, m.room, m.text);
            if (m.text[strlen(m.text)-1] != '\n') printf("\n");
            fflush(stdout);
        }
    }
}

static int join_room(const char* room){
    // pedir unión
    message_t j = {0};
    j.mtype = TYPE_JOIN;
    j.pid   = mypid;
    s_copy(j.name, sizeof(j.name), myname);
    s_copy(j.room, sizeof(j.room), room);
    if (msgsnd(g_qid, &j, sizeof(j)-sizeof(long), 0) < 0) { perror("msgsnd JOIN"); return -1; }

    // respuesta (mtype=PID) con key de sala en text
    message_t rsp;
    if (msgrcv(g_qid, &rsp, sizeof(rsp)-sizeof(long), (long)mypid, 0) < 0) { perror("msgrcv JOIN rsp"); return -1; }
    rkey = (key_t)atoi(rsp.text);
    room_qid = msgget(rkey, 0600);
    if (room_qid < 0) { perror("msgget room"); return -1; }

    // arrancar/relanzar lector
    s_copy(current_room, sizeof(current_room), room);
    if (reader_pid > 0) { kill(reader_pid, SIGTERM); reader_pid = -1; usleep(50000); }
    reader_pid = fork();
    if (reader_pid == 0) reader_loop();

    printf("Te has unido a la sala: %s\n", current_room);
    return 0;
}

int main(int argc, char** argv){
    if (argc < 2) { fprintf(stderr, "Uso: %s <Nombre>\n", argv[0]); return 1; }
    s_copy(myname, sizeof(myname), argv[1]);
    mypid = getpid();

    signal(SIGINT, cleanup);
    signal(SIGTERM, cleanup);

    g_qid = msgget(GLOBAL_KEY, 0600);
    if (g_qid < 0) { perror("msgget GLOBAL"); return 1; }

    printf("Bienvenido, %s. Salas disponibles: General, Deportes\n", myname);
    printf("Comandos: join <sala> | say <mensaje> | exit\n");

    char line[1024];
    while (fputs("> ", stdout), fflush(stdout), fgets(line, sizeof(line), stdin)) {
        if (strncmp(line, "join ", 5) == 0) {
            char room[MAX_ROOM] = {0};
            sscanf(line+5, "%63[^\n]", room);
            if (!room[0]) { puts("Sala inválida"); continue; }
            join_room(room);
        } else if (strncmp(line, "say ", 4) == 0) {
            if (room_qid < 0) { puts("Únete primero con: join <Sala>"); continue; }
            message_t m = {0};
            m.mtype = ROOM_MSG;
            m.pid   = mypid;
            s_copy(m.name, sizeof(m.name), myname);
            s_copy(m.room, sizeof(m.room), current_room);
            s_copy(m.text, sizeof(m.text), line+4);
            if (msgsnd(room_qid, &m, sizeof(m)-sizeof(long), 0) < 0) perror("msgsnd room");
        } else if (strncmp(line, "exit", 4) == 0) {
            cleanup(0);
            break;
        } else {
            puts("Comandos válidos: join <Sala> | say <mensaje> | exit");
        }
    }
    return 0;
}
