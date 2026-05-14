#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#define MOSQ_SUB "mosquitto_sub"
#define MOSQ_PUB "mosquitto_pub"

#define MQTT_HOST "localhost"

#define START_TOPIC "ttt/control/start"
#define PC_MOVE_TOPIC "ttt/move/pc"
#define ESP_MOVE_TOPIC "ttt/move/esp32"
#define STATUS_TOPIC "ttt/status"
#define AVAILABLE_TOPIC "ttt/available"
#define BOARD_TOPIC "ttt/board"

char board[3][3] = {{' ', ' ', ' '}, {' ', ' ', ' '}, {' ', ' ', ' '}}; // initialize the game board with empty spaces
enum directions
{
    HORIZONTAL,
    VERTICAL,
    DIAGONAL
};

void printBoard();
void resetBoard();
void playGame(bool singlePlayer);
void playerTurn(int player, bool singlePlayer, char mark);
bool winCheck(enum directions dir, char mark);

bool getMessageFromMqtt(const char *topic, char *message, int messageSize);
bool getMoveFromMqtt(const char *topic, int *row, int *col);
bool getModeFromMqtt(bool *singlePlayer);

void publishMqtt(const char *topic, const char *message);
void publishStatus(const char *message);
void publishAvailablePositions();
void publishBoard();

void buildAvailablePositions(char *available, int size);
bool getCpuMove(int *row, int *col);
void publishRetainedMqtt(const char *topic, const char *message);

int main()
{
    bool running = true;
    bool singlePlayer;
    printf("Tic-Tac-Toe MQTT server running.\n");
    printf("Waiting for mode on %s...\n", START_TOPIC);    
    while(running)
    {
	publishStatus("Waiting for mode: 1 or 2");
	
	if(!getModeFromMqtt(&singlePlayer))
	{
	    printf("Failed to read game mode.\n");
	    publishStatus("Failed to read game mode");
	    continue;
	}

	resetBoard();
	publishBoard();
	publishAvailablePositions();
	
	if (singlePlayer)
	{
	    printf("Starting 1P mode.\n");
	    publishStatus("Starting 1P mode");
	}
	else
	{
	    printf("Starting 2P mode.\n");
	    publishStatus("Starting 2P mode");
	}
    playGame(singlePlayer);
    publishStatus("Send 1 or 2 to play again.");
    }
    return 0;
}

void printBoard()
{
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            printf(" %c", board[i][j]);
            if(j < 2)
            printf(" |");
        }
        printf("\n"  );
        if(i < 2)
        {
            for (int k = 0; k < 11; k++)
                printf("-");
        }
        printf("\n");
    }
}

void resetBoard()
{
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            board[i][j] = ' ';
        }
    }
}

void playerTurn(int player, bool singlePlayer, char mark)
{
    int playerNum = (player % 2 == 0) ? 2 : 1; // determine which player's turn it is based on the turn number
    bool validMove = false;
    const char *topic;
    bool cpuTurn = false;

    if (singlePlayer && playerNum == 2)
	cpuTurn = true;
    else if (playerNum == 1)
	topic = PC_MOVE_TOPIC;
    else
	topic = ESP_MOVE_TOPIC;

    while(!validMove)
    {
        int row, col;
	char statusMessage[96];
	if (cpuTurn)
	    snprintf(statusMessage, sizeof(statusMessage), "CPU turn");
	else
	    snprintf(statusMessage, sizeof(statusMessage), "Player %d's turn", playerNum);

	publishStatus(statusMessage);
	publishBoard();
	publishAvailablePositions();
	printBoard();

	if (cpuTurn)
	{
	    if (!getCpuMove(&row, &col))
	    {
		printf("CPU failed to choose a move.\n");
		publishStatus("CPU failed to choose move");
		continue;
	    }
	    printf("CPU chose row %d, col %d\n", row, col);
	}


	else
	{
            printf("Waiting for Player %d move on topic %s...\n", playerNum, topic);

            if (!getMoveFromMqtt(topic, &row, &col)) 
            {
                printf("Could not read move from MQTT. Try again.\n");
	        publishStatus("Could not read move");
                continue;
            }
	}

	if(row < 1 || row > 3 || col < 1 || col > 3)
        {
	    printf("Invalid input.\n");
	    publishStatus("Invalid move");
	}
        else if (board[row - 1][col - 1] != ' ')
	{
	    printf("Space already occupied.\n");
	    publishStatus("Space already occupied.");
	}  
        else
        {
            board[row - 1][col - 1] = mark; // update the game board with the player's mark
            validMove = true; // exit the loop since a valid move has been made

	    if (cpuTurn)
	    {
		char cpuMessage[64];
		int cell = (row - 1) * 3 + col;

		snprintf(cpuMessage, sizeof(cpuMessage), "CPU chose %d", cell);
		publishStatus(cpuMessage);
	    }
	    else
		publishStatus("Move accepted");
	    publishBoard();
	    publishAvailablePositions();
        }
    }
}

bool winCheck(enum directions dir, char mark)
{
    if (dir == DIAGONAL)
    {
        int check1 = 0;
        int check2 = 0;
        for (int i = 0; i < 3; i++)
        {
            if(board[i][i] == mark)
                check1++;
            if(board[i][2 - i] == mark)
                check2++;
        }
        if(check1 == 3 || check2 == 3)
            return true;
    }

    for(int i = 0; i < 3; i++)
    {
        int inARow = 0;
        {
            for (int j = 0; j < 3; j++)
            {
                int row, col;
                if(dir == HORIZONTAL)
                {
                    row = i;
                    col = j;
                }
                else
                {
                    row = j;
                    col = i;
                }
                if(board[row][col] == mark)
                    inARow++;
            }
            if(inARow == 3)
                return true;
        }
    }
    return false;
}

void playGame(bool singlePlayer)
{
    // This function will contain the main game loop for both single player and multiplayer modes.
    // It will handle player turns, check for wins/draws, and update the game board accordingly.
    int turn = 1; // odd turns for player 1 (X), even turns for player 2 or CPU (O)
    int spaceCount = 9; // variable to keep track of how many spaces are left on the board, starts at 9 and decreases with each move
    char mark;
    
    while(spaceCount > 0)
    {
        mark = (turn % 2 == 0) ? 'O' : 'X';
        playerTurn(turn, singlePlayer, mark);
        if(winCheck(HORIZONTAL, mark) || winCheck(VERTICAL, mark) || winCheck(DIAGONAL, mark))
        {
	    char message[64];
            printBoard();
            snprintf(message, sizeof(message), "Player %d wins!", (turn % 2 == 0) ? 2 : 1);
	    printf("%s\n", message);
	    publishStatus(message);
	    publishBoard();
	    publishAvailablePositions();
            return;
        }
        turn++;
        spaceCount--;
    }
    printBoard();
    printf("Tie game.\n");
    publishStatus("Tie game");
    publishBoard();
    publishAvailablePositions();
}

bool getMoveFromMqtt(const char *topic, int *row, int *col)
{
    char message[64];

    if (!getMessageFromMqtt(topic, message, sizeof(message)))
    {
        return false;
    }

    int cell;

    if (sscanf(message, "%d", &cell) != 1)
    {
        printf("Invalid MQTT payload: %s\n", message);
        return false;
    }

    if (cell < 1 || cell > 9)
    {
        printf("MQTT move must be 1-9.\n");
        return false;
    }

    *row = (cell - 1) / 3 + 1;
    *col = (cell - 1) % 3 + 1;

    return true;
}

bool getMessageFromMqtt(const char *topic, char *message, int messageSize)
{
    char command[256];

    snprintf(
        command,
        sizeof(command),
        "%s -h %s -t %s -C 1",
        MOSQ_SUB,
        MQTT_HOST,
        topic
    );

    FILE *fp = popen(command, "r");

    if (fp == NULL)
    {
        printf("Failed to run mosquitto_sub.\n");
        return false;
    }

    if (fgets(message, messageSize, fp) == NULL)
    {
        printf("No MQTT message received.\n");
        pclose(fp);
        return false;
    }

    pclose(fp);

    message[strcspn(message, "\r\n")] = '\0';

    return true;
}

bool getModeFromMqtt(bool *singlePlayer)
{
    char message[64];

    if (!getMessageFromMqtt(START_TOPIC, message, sizeof(message)))
    {
        return false;
    }

    if (strcmp(message, "1") == 0)
    {
        *singlePlayer = true;
        return true;
    }

    if (strcmp(message, "2") == 0)
    {
        *singlePlayer = false;
        return true;
    }

    printf("Invalid mode: %s\n", message);
    publishStatus("Invalid mode. Send 1 or 2.");
    return false;
}

void publishMqtt(const char *topic, const char *message)
{
    char command[512];

    snprintf(
        command,
        sizeof(command),
        "%s -h %s -t %s -m \"%s\"",
        MOSQ_PUB,
        MQTT_HOST,
        topic,
        message
    );

    int result = system(command);

    if (result != 0)
    {
        printf("Failed to publish to %s\n", topic);
    }
}

void publishStatus(const char *message)
{
    publishMqtt(STATUS_TOPIC, message);
}

void publishBoard()
{
    char boardMessage[10];
    int index = 0;

    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            if (board[i][j] == ' ')
                boardMessage[index] = '-';
            else
                boardMessage[index] = board[i][j];
            index++;
        }
    }

    boardMessage[index] = '\0';

    publishRetainedMqtt(BOARD_TOPIC, boardMessage);
}

void publishAvailablePositions()
{
    char available[64];
    buildAvailablePositions(available, sizeof(available));
    publishMqtt(AVAILABLE_TOPIC, available);
}

void buildAvailablePositions(char *available, int size)
{
    char temp[8];

    available[0] = '\0';
    for (int i = 0; i < 3; i++)
    {
	for (int j = 0; j < 3; j++)
	{
	    if(board[i][j] == ' ')
	    {
		int cell = i * 3 + j + 1;
		snprintf(temp, sizeof(temp), "%d ", cell);

		if(strlen(available) + strlen(temp) < size)
		    strcat(available, temp);
	    }
	}
    }
    if(strlen(available) == 0)
	strcpy(available, "none");
}

bool getCpuMove(int *row, int *col)
{
    char available[64];
    char command[256];
    char message[64];
    buildAvailablePositions(available, sizeof(available));

    if (strcmp(available, "none") == 0)
	return false;

    snprintf(command, sizeof(command), "./tictactoe_CPU.sh \"%s\"", available);
    FILE *fp = popen(command, "r");

    if (fp == NULL)
    {
	printf("Failed to run cpu_player.sh.\n");
	return false;
    }
    if (fgets(message, sizeof(message), fp) == NULL)
    {
	printf("No CPU move received.\n");
	pclose(fp);
	return false;
    }

    pclose(fp);
    message[strcspn(message, "\r\n")] = '\0';

    int cell;

    if (sscanf(message, "%d", &cell) !=1)
    {
	printf("Invalid CPU move: %s\n", message);
	return false;
    }

    if (cell < 1 || cell > 9)
    {
	printf("CPU move must be 1-9.\n");
	return false;
    }

    *row = (cell - 1) / 3+1;
    *col = (cell - 1) % 3+1;
    return true;
}

void publishRetainedMqtt(const char *topic, const char *message)
{
    char command[512];

    snprintf(command, sizeof(command), "%s -h %s -t %s -m \"%s\" -r", MOSQ_PUB, MQTT_HOST, topic, message);
    int result = system(command);

    if (result != 0)
	printf("Failed to publish retained message to %s\n", topic);
}
