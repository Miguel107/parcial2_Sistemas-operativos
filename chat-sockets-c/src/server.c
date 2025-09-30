// Servidor central - Chat con colas de mensajes 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#define GLOBAL_KEY 0x12345
#define MAX_TEXT   512
#define MAX_NAME   64
#define MAX_ROOM   64
#define MAX_ROOMS  128
#define MAX_CLIENTS 256

// Tipos para la cola global
#define TYPE_JOIN  1L
#define TYPE_EXIT  2L
// Tipo para mensajes cliente->sala
#define ROOM_MSG   1L

typedef struct {
    long mtype;       
    pid_t pid;
    char name[MAX_NAME];
    char room[MAX_ROOM];
    char text[MAX_TEXT]; 
} message_t;

typedef struct {
    char room[MAX_ROOM];
    key_t key;
    int   qid;
    pid_t members[MAX_CLIENTS];
    int   mcount;
} room_t;

static int    g_qid = -1;      // cola global
static room_t rooms[MAX_ROOMS];
static int    running = 1;


static void s_copy(char *dst, size_t dsz, const char *src) {
    if (!dst || dsz == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    
    (void)snprintf(dst, dsz, "%s", src);
}

static unsigned long hash(const char *s) {
    unsigned long h = 5381; int c;
    while ((c = *s++)) h = ((h<<5)+h)+ (unsigned char)c;
    return h & 0xFFFFFF;
}
static key_t room_key(const char *room) { return 0x60000000 | hash(room); }

static int find_room(const char *room) {
    for (int i=0;i<MAX_ROOMS;i++)
        if (rooms[i].qid && strcmp(rooms[i].room,room)==0) return i;
    return -1;
}
static int ensure_room(const char *room) {
    int idx = find_room(room);
    if (idx>=0) return idx;
    for (int i=0;i<MAX_ROOMS;i++) if (!rooms[i].qid) {
        s_copy(rooms[i].room, sizeof(rooms[i].room), room);
        rooms[i].key = room_key(room);
        rooms[i].qid = msgget(rooms[i].key, IPC_CREAT|0600);
        rooms[i].mcount = 0;
        if (rooms[i].qid < 0) { perror("msgget sala"); exit(1); }
        printf("[SERVER] Sala creada '%s' key=0x%x qid=%d\n", rooms[i].room, rooms[i].key, rooms[i].qid);
        return i;
    }
    return -1;
}
static void add_member(int ridx, pid_t pid) {
    for (int k=0; k<rooms[ridx].mcount; ++k)
        if (rooms[ridx].members[k]==pid) return;
    if (rooms[ridx].mcount < MAX_CLIENTS) rooms[ridx].members[rooms[ridx].mcount++] = pid;
}
static void remove_member(int ridx, pid_t pid) {
    int m = rooms[ridx].mcount;
    for (int k=0; k<m; ++k)
        if (rooms[ridx].members[k]==pid) {
            rooms[ridx].members[k] = rooms[ridx].members[m-1];
            rooms[ridx].mcount--;
            return;
        }
}

static void broadcast(int ridx, pid_t from, const char* name, const char* text) {
    message_t out;
    memset(&out, 0, sizeof(out));
    s_copy(out.room, sizeof(out.room), rooms[ridx].room);
    s_copy(out.name, sizeof(out.name), name);
    s_copy(out.text, sizeof(out.text), text);
    for (int k=0; k<rooms[ridx].mcount; ++k) {
        pid_t target = rooms[ridx].members[k];
        if (target == from) continue;       
        out.mtype = (long)target;           
        if (msgsnd(rooms[ridx].qid, &out, sizeof(out)-sizeof(long), 0) < 0)
            perror("msgsnd room_out");
    }
}

static void on_sig(int s){ (void)s; running = 0; }

int main(void) {
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);

    g_qid = msgget(GLOBAL_KEY, IPC_CREAT|0600);
    if (g_qid < 0) { perror("msgget GLOBAL"); return 1; }
    printf("Servidor de chat iniciado. Esperando clientes...\n");

    while (running) {
        // 1) JOIN/EXIT de la cola GLOBAL 
        message_t ctrl;
        ssize_t r = msgrcv(g_qid, &ctrl, sizeof(ctrl)-sizeof(long), 0, IPC_NOWAIT);
        if (r > 0) {
            if (ctrl.mtype == TYPE_JOIN) {
                int ridx = ensure_room(ctrl.room);
                if (ridx < 0) { fprintf(stderr, "No se pudo crear sala\n"); continue; }
                add_member(ridx, ctrl.pid);
                printf("[JOIN] %s (pid=%d) -> %s\n", ctrl.name, ctrl.pid, ctrl.room);

                // respuesta con la key de la sala 
                message_t rsp = {0};
                rsp.mtype = (long)ctrl.pid;
                (void)snprintf(rsp.text, sizeof(rsp.text), "%d", rooms[ridx].key);
                if (msgsnd(g_qid, &rsp, sizeof(rsp)-sizeof(long), 0) < 0)
                    perror("msgsnd JOIN rsp");
            } else if (ctrl.mtype == TYPE_EXIT) {
                int ridx = find_room(ctrl.room);
                if (ridx >= 0) remove_member(ridx, ctrl.pid);
                printf("[EXIT] %s (pid=%d)\n", ctrl.name, ctrl.pid);
            }
        }

        // 2) Leer mensajes de cada sala
        for (int i=0;i<MAX_ROOMS;i++) if (rooms[i].qid) {
            message_t in;
            ssize_t rr = msgrcv(rooms[i].qid, &in, sizeof(in)-sizeof(long), ROOM_MSG, IPC_NOWAIT);
            if (rr > 0) {
                broadcast(i, in.pid, in.name, in.text);
                printf("[%s] %s: %s", rooms[i].room, in.name, in.text);
                if (in.text[strlen(in.text)-1] != '\n') printf("\n");
            }
        }

        usleep(10000); 
    }

    msgctl(g_qid, IPC_RMID, NULL); // quitar cola global al salir (opcional)
    return 0;
}
