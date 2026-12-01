#include <stdio.h>
#include <sys/sendfile.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

const int MAX_READ = 1024;

void SystemCatBody(int fd);

int main(int ac, char* av[])
{
    // if (ac == 1) //только cat
    // {
    //     char buf[MAX_READ] = {};

    //     while (1)
    //         SystemCatBody(0); //sendfile из fd = 0 возвращает ошибку 
    //         // sendfile(1, 0, NULL, target_st.st_size);

    //     return 0;
    // }

    for (int i = 1; i < ac; i++)
    {
        struct stat target_st;
        if (stat(av[i], &target_st) < 0)
            perror("stat");

        int fd = open(av[i], O_RDONLY);

        sendfile(1, fd, NULL, target_st.st_size);
        close(fd);
    }

}

void SystemCatBody(int fd)
{
    int flag_not_eof = 1;
    char buf[MAX_READ] = {};

    while (flag_not_eof)
    {
        flag_not_eof = read(fd, buf, MAX_READ);
        int err = write(1, buf, flag_not_eof);

        if (err < 0)
            perror("err");
    }
}