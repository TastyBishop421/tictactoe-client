#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#include "raylib.h"

#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 700

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define MOSQ_PUB "C:\\Progra~1\\mosquitto\\mosquitto_pub.exe"
#define MOSQ_SUB "C:\\Progra~1\\mosquitto\\mosquitto_sub.exe"
#else
#define MOSQ_PUB "mosquitto_pub"
#define MOSQ_SUB "mosquitto_sub"
#endif

#define DEFAULT_HOST "mpineda.duckdns.org"

#define START_TOPIC "ttt/control/start"
#define PC_MOVE_TOPIC "ttt/move/pc"
#define WATCH_TOPIC "ttt/#"

#define STATUS_TOPIC "ttt/status"
#define AVAILABLE_TOPIC "ttt/available"
#define BOARD_TOPIC "ttt/board"


typedef struct
{
    char host[128];
    char board[10];
    char status[256];
    char available[256];
    bool enteringMove;
    bool exiting;
} GameClientState;


void trimNewline(char *text);
bool publishMqtt(const char *host, const char *topic, const char *message);
void handleServerUpdate(GameClientState *state, const char *line);
void drawBoard(const char *board);
bool waitForOneUpdate(const char *host, GameClientState *state);
int getPressedDigit(void);
void handleKeyboardInput(GameClientState *state);


int main(void)
{
    GameClientState state = {0};

    strcpy(state.host, DEFAULT_HOST);
    strcpy(state.board, "---------");
    strcpy(state.available, "");
    state.enteringMove = false;
    state.exiting = false;
    strcpy(state.status, "Press 1 for single-player, 2 for multiplayer.");

    printf("Using broker host: %s\n", state.host);

    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "MQTT Tic-Tac-Toe");
    SetTargetFPS(60);

    while (!WindowShouldClose() && !state.exiting)
    {
        handleKeyboardInput(&state);

        BeginDrawing();
        ClearBackground(RAYWHITE);

        DrawText("MQTT Tic-Tac-Toe", 30, 25, 32, BLACK);

        DrawText("1. Start single-player game", 30, 80, 22, DARKGRAY);
        DrawText("2. Start multiplayer game", 30, 110, 22, DARKGRAY);
        DrawText("3. Send move 1-9", 30, 140, 22, DARKGRAY);
        DrawText("4. Manually refresh one update", 30, 170, 22, DARKGRAY);
        DrawText("5. Exit", 30, 200, 22, DARKGRAY);

        drawBoard(state.board);

        DrawText(TextFormat("Available: %s", state.available), 30, 610, 22, DARKGRAY);
        DrawText(state.status, 30, 640, 22, DARKGRAY);

        EndDrawing();
    }

    CloseWindow();

    return 0;
}

void trimNewline(char *text)
{
    text[strcspn(text, "\r\n")] = '\0';
}

bool publishMqtt(const char *host, const char *topic, const char *message)
{
    char command[512];

    snprintf(command, sizeof(command), "%s -h \"%s\" -t \"%s\" -m \"%s\"", MOSQ_PUB, host, topic, message);

    int result = system(command);

    if (result != 0)
    {
        printf("Failed to publish message to topic %s.\n", topic);
        return false;
    }

    return true;
}


bool waitForOneUpdate(const char *host, GameClientState *state)
{
    char command[512];
    char line[512];

    snprintf(command, sizeof(command), "%s -h \"%s\" -t \"%s\" -C 1 -v", MOSQ_SUB, host, WATCH_TOPIC);

    FILE *fp = popen(command, "r");

    if (fp == NULL)
    {
        printf("Failed to run mosquitto_sub.\n");
        return false;
    }

    if (fgets(line, sizeof(line), fp) == NULL)
    {
        printf("No update received.\n");
        pclose(fp);
        return false;
    }

    pclose(fp);
    trimNewline(line);

    handleServerUpdate(state, line);
    return true;
}

void handleServerUpdate(GameClientState *state, const char *line)
{
    char topic[128];
    char message[384];

    topic[0] = '\0';
    message[0] = '\0';

    sscanf(line, "%127s %383[^\n]", topic, message);

    if (strcmp(topic, BOARD_TOPIC) == 0)
    {
        if (strlen(message) >= 9)
        {
            strncpy(state->board, message, 9);
            state->board[9] = '\0';
        }
        else
            strcpy(state->status, "Invalid board update received.");
    }
    else if (strcmp(topic, STATUS_TOPIC) == 0)
    {
        strncpy(state->status, message, sizeof(state->status) - 1);
        state->status[sizeof(state->status) - 1] = '\0';
    }
    else if (strcmp(topic, AVAILABLE_TOPIC) == 0)
    {
        strncpy(state->available, message, sizeof(state->available) - 1);
        state->available[sizeof(state->available) - 1] = '\0';
    }
    else
        strcpy(state->status, "Unknown server update received.");
}

void drawBoard(const char *board)
{
    int startX = 175;
    int startY = 180;
    int cellSize = 140;

    for (int i = 1; i < 3; i++)
    {
        DrawLine(startX + i * cellSize, startY,
                 startX + i * cellSize, startY + 3 * cellSize, BLACK);

        DrawLine(startX, startY + i * cellSize,
                 startX + 3 * cellSize, startY + i * cellSize, BLACK);
    }

    for (int i = 0; i < 9; i++)
    {
        char square = board[i];

        if (square == '-')
        {
            continue;
        }

        int row = i / 3;
        int col = i % 3;

        int x = startX + col * cellSize + 50;
        int y = startY + row * cellSize + 35;

        DrawText(TextFormat("%c", square), x, y, 72, BLACK);
    }
}

int getPressedDigit(void)
{
    if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1)) return 1;
    if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2)) return 2;
    if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3)) return 3;
    if (IsKeyPressed(KEY_FOUR) || IsKeyPressed(KEY_KP_4)) return 4;
    if (IsKeyPressed(KEY_FIVE) || IsKeyPressed(KEY_KP_5)) return 5;
    if (IsKeyPressed(KEY_SIX) || IsKeyPressed(KEY_KP_6)) return 6;
    if (IsKeyPressed(KEY_SEVEN) || IsKeyPressed(KEY_KP_7)) return 7;
    if (IsKeyPressed(KEY_EIGHT) || IsKeyPressed(KEY_KP_8)) return 8;
    if (IsKeyPressed(KEY_NINE) || IsKeyPressed(KEY_KP_9)) return 9;

    return 0;
}

void handleKeyboardInput(GameClientState *state)
{
    int digit = getPressedDigit();

    if (digit == 0)
        return;

    if (state->enteringMove)
    {
        char move[2];

        move[0] = '0' + digit;
        move[1] = '\0';

        if (publishMqtt(state->host, PC_MOVE_TOPIC, move))
        {
            snprintf(state->status, sizeof(state->status), "Sent move: %d", digit);
            waitForOneUpdate(state->host, state);
        }
        else
            snprintf(state->status, sizeof(state->status), "Failed to send move: %d", digit);
        state->enteringMove = false;
        return;
    }
    if (digit == 1)
    {
        if (publishMqtt(state->host, START_TOPIC, "1"))
        {
            strcpy(state->status, "Requested single-player game.");
            waitForOneUpdate(state->host, state);
        }
    }
    else if (digit == 2)
    {
        if (publishMqtt(state->host, START_TOPIC, "2"))
        {
            strcpy(state->status, "Requested multiplayer game.");
            waitForOneUpdate(state->host, state);
        }
    }
    else if (digit == 3)
    {
        waitForOneUpdate(state->host, state);
        state->enteringMove = true;
        strcpy(state->status, "Enter move 1-9.");
    }
    else if (digit == 4)
    {
        strcpy(state->status, "Waiting for server update...");
        waitForOneUpdate(state->host, state);
    }
    else if (digit == 5)
        state->exiting = true;
    else
        strcpy(state->status, "Use 1, 2, 3, 4, or 5 from the main menu.");
}

