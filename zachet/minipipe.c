#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/wait.h>

char** GetArgs(const char* argv, char** buf_to_free);
void MakeStrFromNum(int num);

int main(const int argc, const char* argv[])
{
    if (argc < 3)
    {
        printf("enter 2 cmds\n");
        return 0;
    }

    char* buf1 = NULL;
    char* buf2 = NULL;
    char** arg1 = GetArgs(argv[1], &buf1);
    char** arg2 = GetArgs(argv[2], &buf2);
    int bytes1 = 0, bytes2 = 0;

    char buf[1024] = {};
    int bytes = 0;

    int fds[2] = {}; //создаем для 2х процессов трубу 
            // fds[1] — конец для ЗАПИСИ, fds[0] — для ЧТЕНИЯ
    int fds_out1[2] = {}; // канал от 1й команды до родителя
    int fds_out2[2] = {}; // канал от 2й команды до родителя

    if (pipe(fds) < 0)
        perror("pipe");
    if (pipe(fds_out1) < 0)
        perror("pipe");
    if (pipe(fds_out2) < 0)
        perror("pipe");

    for (int k = 0; k < 2; k++)
    {
        
        int p = fork();

        if (p == 0)
        {
            if (k > 0) 
            {
                dup2(fds[0], 0); //теперь все, что было в трубе -> в stdin
                dup2(fds_out2[1], 1);
            }

            else
            {
                dup2(fds_out1[1], 1);
            }

            close(fds[0]); close(fds[1]);
            close(fds_out1[0]); close(fds_out1[1]);
            close(fds_out2[0]); close(fds_out2[1]);

            if (k == 0)
            {
                int u = execvp(arg1[0], arg1);
                if (u < 0)
                {
                    perror("command not found\n");
                    return 1;
                }
            }
            else
            {
                int u = execvp(arg2[0], arg2);
                if (u < 0)
                {
                    perror("command not found\n");
                    return 1;
                }
            }

            return 0;
        }
    }

    close(fds[0]); //на чтение закрыть
    close(fds_out1[1]); 
    close(fds_out2[1]);

    int counter = 0;

    while ((counter = read(fds_out1[0], buf, sizeof(buf))) > 0)
    {
        bytes1 += counter;
        write(fds[1], buf, counter);
    }
    close(fds_out1[0]);
    close(fds[1]); 

    while ((counter = read(fds_out2[0], buf, sizeof(buf))) > 0)
    {
        bytes2 += counter;
        write(1, buf, counter);
    }
    close(fds_out2[0]);
    
    for (int k = 0; k < 2; k++)
        wait(0);

    char bufff[] = "bytes1, bytes2\n";
    char somespace[] = "      ";
    write(2, bufff, sizeof(bufff));
    MakeStrFromNum(bytes1);
    write(2, somespace, sizeof(somespace));
    MakeStrFromNum(bytes2);

    free(buf1);
    free(buf2);
    free(arg1);
    free(arg2);

    return 0;
}


char** GetArgs(const char* argv, char** buf_to_free)
{
    int len = strlen(argv);
    char* new_mem = (char*)calloc(len + 1, sizeof(char));
    memcpy(new_mem, argv, len + 1);
    *buf_to_free = new_mem; 

    char** args = (char**)calloc(len + 2, sizeof(char*));
    int arg_i = 0;
    bool in_word = false;

    for (int i = 0; i < len; i++)
    {
        if (new_mem[i] == ' ')
        {
            new_mem[i] = '\0';
            in_word = false;
        }
        else if (!in_word)
        {
            args[arg_i] = &new_mem[i]; 
            arg_i++;
            in_word = true;
        }
    }

    args[arg_i] = NULL;
    return args;
}

void MakeStrFromNum(int num)
{
    int i = 0;
    int num1 = num;

    while (num > 0)
    {
        num = num / 10;
        i++;
    }

    char* str = calloc(i + 1, sizeof(char));

    for (int j = 1; j < i + 1; j++)
    {
        str[i - j] = '0' + (num1 % 10);
        num1 = num1 / 10;
    }
    str[i] = '\0';

    write(2, str, i);
    free(str);
}