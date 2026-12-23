// silicon_hcctl.c
// Command line interface for Silicon Hippocampus

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCK_PATH_DEFAULT "/run/silicon-hc.sock"

static void send_cmd(const char *cmd) {
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    const char *sock_path = getenv("SHC_SOCK");
    if (!sock_path || !sock_path[0]) sock_path = SOCK_PATH_DEFAULT;
    memset(addr.sun_path, 0, sizeof(addr.sun_path));
    {
        size_t n = strlen(sock_path);
        if (n >= sizeof(addr.sun_path)) n = sizeof(addr.sun_path) - 1;
        memcpy(addr.sun_path, sock_path, n);
    }

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("connect");
        exit(1);
    }

    write(sock, cmd, strlen(cmd));

    char resp[4096];
    int n = read(sock, resp, sizeof(resp)-1);
    if (n > 0) {
        resp[n] = '\0';
        printf("%s", resp);
    }

    close(sock);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Silicon Hippocampus Control\n");
        printf("Usage:\n");
        printf("  %s burn <text>           - Burn memory into silicon\n", argv[0]);
        printf("  %s recall <cue>          - Recall from associative memory\n", argv[0]);
        printf("  %s emotion <j,f,s,d>   - Set amygdala state (joy,fear,surprise,disgust)\n", argv[0]);
        printf("  %s arousal <level>       - Set reticular arousal (0.0-1.0)\n", argv[0]);
        printf("  %s goal <text>           - Set PFC goal vector\n", argv[0]);
        printf("  %s consolidate           - Trigger REM sleep consolidation\n", argv[0]);
        printf("  %s status                - Show brain state\n", argv[0]);
        printf("\nExamples:\n");
        printf("  %s burn \"Quantum entanglement enables instantaneous correlation\"\n", argv[0]);
        printf("  %s recall \"quantum physics phenomenon\"\n", argv[0]);
        printf("  %s emotion 0.8,0.1,0.5,0.0\n", argv[0]);
        printf("  %s arousal 0.9\n", argv[0]);
        return 1;
    }

    char cmd[4096];

    if (strcmp(argv[1], "burn") == 0 && argc > 2) {
        snprintf(cmd, sizeof(cmd), "BURN:%s", argv[2]);
        send_cmd(cmd);

    } else if (strcmp(argv[1], "recall") == 0 && argc > 2) {
        snprintf(cmd, sizeof(cmd), "RECALL:%s", argv[2]);
        send_cmd(cmd);

    } else if (strcmp(argv[1], "emotion") == 0 && argc > 2) {
        snprintf(cmd, sizeof(cmd), "EMOTION:%s", argv[2]);
        send_cmd(cmd);

    } else if (strcmp(argv[1], "arousal") == 0 && argc > 2) {
        snprintf(cmd, sizeof(cmd), "AROUSAL:%s", argv[2]);
        send_cmd(cmd);

    } else if (strcmp(argv[1], "goal") == 0 && argc > 2) {
        snprintf(cmd, sizeof(cmd), "GOAL:%s", argv[2]);
        send_cmd(cmd);

    } else if (strcmp(argv[1], "consolidate") == 0) {
        send_cmd("CONSOLIDATE");

    } else if (strcmp(argv[1], "status") == 0) {
        send_cmd("STATUS");

    } else {
        printf("Unknown command: %s\n", argv[1]);
        return 1;
    }

    return 0;
}
