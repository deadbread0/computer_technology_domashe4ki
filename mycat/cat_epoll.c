#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/wait.h>

#define N 5 // кол-во детей
#define E (N - 1) // кол-во связей
#define SZ 4096
#define MAX (E * 2)

struct Edge {
    int r, w; //фд для чтения и записи
    char buf[SZ];
    int len, eof;
};

int copy(int in, int out)
{
    char buf[SZ];
    ssize_t n;

    while ((n = read(in, buf, SZ)) > 0) {
        int pos = 0;
        while (pos < n) {
            ssize_t w = write(out, buf + pos, n - pos);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) return -1;
            pos += w;
        }
    }
    return 0;
}

int first(int argc, char **argv, int out)
{
    if (argc == 1) return copy(STDIN_FILENO, out);

    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);

        if (fd < 0) {
            perror(argv[i]);
            return -1;
        }

        copy(fd, out);
        if (fd != 0) close(fd);
    }
    return 0;
}

// закрываем все кроме x, y
void close_unused(int a[N][2], int b[N][2], int x, int y)
{
    for (int i = 0; i < N; i++)
        for (int j = 0; j < 2; j++) {
            if (a[i][j] >= 0 && a[i][j] != x && a[i][j] != y)
                close(a[i][j]);
            if (b[i][j] >= 0 && b[i][j] != x && b[i][j] != y)
                close(b[i][j]);
        }
}


int main(int argc, char *argv[])
{
    int p_to_c[N][2], c_to_p[N][2];
    pid_t pid[N] = {0};

    for (int i = 0; i < N; i++) {
        p_to_c[i][0] = p_to_c[i][1] = -1;
        c_to_p[i][0] = c_to_p[i][1] = -1;
    }

    for (int i = 1; i < N; i++) pipe(p_to_c[i]);
    for (int i = 0; i < E; i++) pipe(c_to_p[i]);

    for (int i = 0; i < N; i++) {
        pid[i] = fork();

        if (pid[i] == 0) {
            int in = i == 0 ? -1 : p_to_c[i][0];
            int out = i == N - 1 ? -1 : c_to_p[i][1];

            close_unused(p_to_c, c_to_p, in, out);

            if (i == 0)
                first(argc, argv, out);
            else if (i == N - 1)
                copy(in, 1);
            else
                copy(in, out);

            _exit(0);
        }
    }

    struct Edge e[E];

    for (int i = 0; i < N; i++) {
        if (p_to_c[i][0] >= 0) close(p_to_c[i][0]);
        if (c_to_p[i][1] >= 0) close(c_to_p[i][1]);
    }

    for (int i = 0; i < E; i++) {
        e[i] = (struct Edge) {
            .r = c_to_p[i][0],
            .w = p_to_c[i + 1][1]
        };

        fcntl(e[i].r, F_SETFL, fcntl(e[i].r, F_GETFL) | O_NONBLOCK); // чтобы родитель не блокировался на чтении и записи
        fcntl(e[i].w, F_SETFL, fcntl(e[i].w, F_GETFL) | O_NONBLOCK);
    }

    int ep = epoll_create1(0);

    for (int i = 0; i < E; i++) {
        struct epoll_event ev = {
            .events = EPOLLIN, //сообщить когда пайп готов к чтению
            .data.u32 = i // сохранение индекса перехода
        };
        epoll_ctl(ep, EPOLL_CTL_ADD, e[i].r, &ev);
    }

    struct epoll_event events[MAX];
    int done = 0;

    while (done < E) {
        int n = epoll_wait(ep, events, MAX, -1); // ждем пока хотя бы 1 пайп будет готов к чтению

        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }

        for (int j = 0; j < n; j++) {
            int i = events[j].data.u32;
            struct Edge *p = &e[i];

            if (!p->eof && p->len < SZ) {
                ssize_t r = read(p->r, p->buf + p->len, SZ - p->len);

                if (r > 0) p->len += r;
                else if (r == 0) {
                    epoll_ctl(ep, EPOLL_CTL_DEL, p->r, NULL);
                    close(p->r);
                    p->r = -1;
                    p->eof = 1;
                }
            }

            if (p->len > 0) {
                ssize_t w = write(p->w, p->buf, p->len);

                if (w > 0) {
                    p->len -= w;
                    memmove(p->buf, p->buf + w, p->len); // вдруг write записал не все из буфера
                }
            }

            if (p->eof && p->len == 0) {
                close(p->w);
                p->w = -1;
                done++;
            }
        }
    }

    close(ep);

    for (int i = 0; i < N; i++)
        waitpid(pid[i], NULL, 0);

    return 0;
}
