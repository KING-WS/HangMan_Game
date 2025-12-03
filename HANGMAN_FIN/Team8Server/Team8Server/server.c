// 서버 코드
// 기초프로젝트 11분반 8팀 
// 영어 단어 학습 프로그램
//개발 기간 : 24.5.8 ~ 24.6.23
//참조 : 오픈AI, https://bluishy.tistory.com/16

#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#pragma comment(lib, "ws2_32")

#include <stdio.h>
#include <stdlib.h>
#include <winsock2.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <process.h>
#include <Windows.h>

// 서버가 사용할 포트 번호
#define PORT 55555
// 버퍼 크기
#define MAX_BUFFER 1024
// 최대 사용자 수
#define MAX_USERS 100
// 단어와 의미의 최대 길이
#define MAX_WORD_LENGTH 100
#define MAX_MEANING_LENGTH 100
// 파일 이름 정의
#define DICTIONARY_FILE "words.txt"
#define RANK_FILE "rank.txt"

// 사용자 정보를 저장할 구조체
typedef struct {
    char username[50];
    char password[50];
} User;

// 클라이언트 데이터를 저장할 구조체
typedef struct {
    SOCKET socket;
    int score;
    char username[50];
} ClientData;

// 단어와 의미를 연결리스트로 저장할 구조체
typedef struct Node {
    char word[50];
    char meaning[100];
    struct Node* next;
} Node;

// 전역 변수 선언
char** hangman_words = NULL;
int hangman_word_count = 0;
User users[MAX_USERS];
int user_count = 0;
Node* head = NULL;
HANDLE hMutex;

// 함수 선언
void LoadHangmanWords(const char* filename);
int read_credentials(User users[], int max_users);
bool LoginInfo(const char* inputID, const char* inputPassword, bool isSuccess);
int LoginMain(User users[], int user_count, const char* inputID, const char* inputPassword);
void handle_client(void* arg);
void handle_game(ClientData* clientData);
void handle_dictionary(SOCKET client_socket);
void handle_quiz(SOCKET client_socket);
void handle_rank(SOCKET client_socket);
void SaveScore(const char* username, int score);
void LoadWordsFromFile(const char* filename);
char* drawHangman(int num);
void error(const char* msg);
void send_menu(SOCKET client_socket);

// 메인 함수
int main() {
    WSADATA wsaData;
    SOCKET server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    int addr_size;

    // 랜덤 시드 설정
    srand((unsigned)time(NULL));

    // Winsock 초기화
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("WSAStartup 오류\n");
        return 1;
    }

    // 사용자 자격 증명 읽기
    user_count = read_credentials(users, MAX_USERS);
    // 행맨 게임 단어 로드
    LoadHangmanWords("words.txt");
    // 사전 단어 로드
    LoadWordsFromFile(DICTIONARY_FILE);

    // 뮤텍스 생성 (동기화 객체)
    hMutex = CreateMutex(NULL, FALSE, NULL);

    // 서버 소켓 생성
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        printf("소켓 생성 실패\n");
        WSACleanup();
        return 1;
    }
    printf("서버 소켓이 생성되었습니다.\n");

    // 서버 주소 설정
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // 소켓 바인딩
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        printf("바인딩 실패\n");
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    printf("포트 번호 %d로 바인딩 성공\n", PORT);

    // 연결 대기 시작
    if (listen(server_socket, 5) == SOCKET_ERROR) {
        printf("연결 대기 실패\n");
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    printf("서버가 연결 요청을 기다리는 중입니다...\n");

    // 클라이언트 연결 처리 루프
    while (1) {
        addr_size = sizeof(client_addr);
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &addr_size);
        if (client_socket == INVALID_SOCKET) {
            printf("클라이언트 연결 허용 실패\n");
            continue;
        }
        printf("클라이언트 연결 성공!\n");

        // 새로운 클라이언트 스레드 생성
        _beginthread(handle_client, 0, (void*)client_socket);
    }

    // 서버 소켓 닫기
    closesocket(server_socket);
    WSACleanup();
    return 0;
}

// 행맨 게임 단어 로드 함수
void LoadHangmanWords(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        printf("파일을 열 수 없습니다: %s\n", filename);
        exit(1);
    }

    char line[MAX_WORD_LENGTH + MAX_MEANING_LENGTH];
    while (fgets(line, sizeof(line), file)) {
        hangman_word_count++;
    }

    hangman_words = (char**)malloc(hangman_word_count * sizeof(char*));
    if (!hangman_words) {
        perror("Memory allocation failed");
        exit(1);
    }

    fseek(file, 0, SEEK_SET);
    int i = 0;
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\n")] = '\0';
        char* english_word = strtok(line, " ");
        if (english_word) {
            hangman_words[i] = (char*)malloc((strlen(english_word) + 1) * sizeof(char));
            if (!hangman_words[i]) {
                perror("Memory allocation failed");
                exit(1);
            }
            strcpy(hangman_words[i], english_word);
            i++;
        }
    }

    fclose(file);
    hangman_word_count = i;
}

// 사용자 자격 증명 읽기 함수
int read_credentials(User users[], int max_users) {
    FILE* file = fopen("Users.txt", "r");
    if (file == NULL) {
        perror("계정 정보 파일을 열 수 없습니다.");
        exit(EXIT_FAILURE);
    }

    int count = 0;
    while (fscanf(file, "%s %s", users[count].username, users[count].password) != EOF && count < max_users) {
        count++;
    }

    fclose(file);
    return count;
}

// 로그인 시도 기록 함수
bool LoginInfo(const char* inputID, const char* inputPassword, bool isSuccess) {
    FILE* file = fopen("login_attempts.txt", "a");
    if (file == NULL) {
        perror("로그인 시도 정보 파일을 열 수 없습니다.");
        return false;
    }

    time_t now = time(NULL);
    char* time_str = ctime(&now);
    if (time_str == NULL) {
        perror("시간을 얻을 수 없습니다.");
        fclose(file);
        return false;
    }
    time_str[strlen(time_str) - 1] = '\0';

    fprintf(file, "ID: %s, PW: %s, Time: %s, Success: %s\n",
        inputID, inputPassword, time_str, isSuccess ? "True" : "False");

    fclose(file);
    return true;
}

// 로그인 처리 함수
int LoginMain(User users[], int user_count, const char* inputID, const char* inputPassword) {
    for (int i = 0; i < user_count; i++) {
        if (strcmp(users[i].username, inputID) == 0 && strcmp(users[i].password, inputPassword) == 0) {
            LoginInfo(inputID, inputPassword, true);
            return 0;
        }
    }
    printf("로그인 실패\n");
    LoginInfo(inputID, inputPassword, false);
    return 1;
}

// 오류 메시지 출력 함수
void error(const char* msg) {
    perror(msg);
    exit(1);
}

// 메뉴 전송 함수
void send_menu(SOCKET client_socket) {
    char menu[] = "\n메뉴\n1. 행맨 게임\n2. 오늘의 단어\n3. 단어 사전\n4. 랭크 보기\n5. 종료\n선택: ";
    send(client_socket, menu, strlen(menu), 0);
    printf("Sent menu to client.\n");
}

// 클라이언트 요청 처리 함수
void handle_client(void* arg) {
    SOCKET client_socket = (SOCKET)arg;
    char buffer[MAX_BUFFER];
    char user_input[50], pass_input[50];
    int bytes_received;

    // 사용자 이름 수신
    bytes_received = recv(client_socket, user_input, sizeof(user_input) - 1, 0);
    if (bytes_received <= 0) {
        printf("사용자 이름 수신 실패\n");
        closesocket(client_socket);
        return;
    }
    user_input[bytes_received] = '\0';

    // 비밀번호 수신
    bytes_received = recv(client_socket, pass_input, sizeof(pass_input) - 1, 0);
    if (bytes_received <= 0) {
        printf("비밀번호 수신 실패\n");
        closesocket(client_socket);
        return;
    }
    pass_input[bytes_received] = '\0';

    struct sockaddr_in client_info;
    int addr_len = sizeof(client_info);
    getpeername(client_socket, (struct sockaddr*)&client_info, &addr_len);
    char* client_ip = inet_ntoa(client_info.sin_addr);

    // 로그인 처리
    int login_success = LoginMain(users, user_count, user_input, pass_input);

    if (login_success == 0) {
        strcpy(buffer, "로그인 성공!\n");
        printf("클라이언트 IP: %s, ID: %s, 로그인 성공\n", client_ip, user_input);
        send(client_socket, buffer, strlen(buffer), 0);

        while (1) {
            send_menu(client_socket);

            // 클라이언트로부터 메뉴 선택 입력 수신
            bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
            if (bytes_received <= 0) {
                printf("메뉴 선택 수신 실패\n");
                closesocket(client_socket);
                return;
            }
            buffer[bytes_received] = '\0';
            printf("Received menu choice from client: %s\n", buffer);  // 로그 추가
            int choice = atoi(buffer);
            printf("클라이언트 선택: %d\n", choice);  // 선택된 값을 확인하는 로그 추가

            ClientData* clientData = (ClientData*)malloc(sizeof(ClientData));
            clientData->socket = client_socket;
            clientData->score = 0;
            strcpy(clientData->username, user_input);

            switch (choice) {
            case 1:
                handle_game(clientData);
                break;
            case 2:
                handle_quiz(client_socket);
                break;
            case 3:
                handle_dictionary(client_socket);
                break;
            case 4:
                handle_rank(client_socket);
                break;
            case 5:
                strcpy(buffer, "프로그램을 종료합니다.\n");
                send(client_socket, buffer, strlen(buffer), 0);
                closesocket(client_socket);
                free(clientData);
                return;
            default:
                strcpy(buffer, "잘못된 선택입니다. 다시 시도하세요.\n");
                send(client_socket, buffer, strlen(buffer), 0);
                break;
            }
        }
    }
    else {
        strcpy(buffer, "로그인 실패....\n");
        printf("클라이언트 IP: %s, ID: %s, 로그인 실패\n", client_ip, user_input);
        send(client_socket, buffer, strlen(buffer), 0);
        closesocket(client_socket);
    }
}

// 정답 확인 함수
int checkAnswer(const char* word, const char* guess) {
    return strcmp(word, guess) == 0;
}

// 행맨 그림 출력 함수
char* drawHangman(int num) {
    char* hangman;
    switch (num) {
    case 0:
        hangman = "┌───┐\n│\n│\n│\n│\n└──────\n";
        break;
    case 1:
        hangman = "┌───┐\n│  O\n│\n│\n│\n└──────\n";
        break;
    case 2:
        hangman = "┌───┐\n│  O\n│  |\n│\n│\n└──────\n";
        break;
    case 3:
        hangman = "┌───┐\n│  O\n│ /|\n│\n│\n└──────\n";
        break;
    case 4:
        hangman = "┌───┐\n│  O\n│ /|\\\n│\n│\n└──────\n";
        break;
    case 5:
        hangman = "┌───┐\n│  O\n│ /|\\\n│ /\n│\n└──────\n";
        break;
    case 6:
        hangman = "┌───┐\n│  O\n│ /|\\\n│ / \\\n│\n└──────\n";
        break;
    case 7:
        hangman = "┌───┐\n│  O\n│  X\n│ /|\\\n│ / \\\n└──────\n";
        break;
    default:
        hangman = "drawing error\n";
        break;
    }
    return hangman;
}

// 행맨 게임 처리 함수
void handle_game(ClientData* clientData) {
    char buffer[MAX_BUFFER];
    int play_again = 1;

    sprintf_s(buffer, MAX_BUFFER, "Connected to the Hangman game!\n");
    send(clientData->socket, buffer, (int)strlen(buffer), 0);

    // 각 게임 시작 시 시드 설정
    srand((unsigned)time(NULL) ^ (unsigned)GetCurrentThreadId());

    while (play_again) {
        int round = 1;

        while (1) {
            // 랜덤 단어 선택
            int word_index = rand() % hangman_word_count;
            const char* word = hangman_words[word_index];
            int word_len = (int)strlen(word);
            char* guessed_word = (char*)malloc(word_len + 1);
            if (!guessed_word) {
                error("Memory allocation failed");
            }
            memset(guessed_word, '_', word_len);
            guessed_word[word_len] = '\0';

            int attempts = 0;
            int guessed = 0;

            sprintf_s(buffer, MAX_BUFFER, "ROUND %d\n", round);
            send(clientData->socket, buffer, (int)strlen(buffer), 0);

            while (attempts < 7 && !guessed) {
                memset(buffer, 0, MAX_BUFFER);
                sprintf_s(buffer, MAX_BUFFER, "Current word: %s\nAttempts left: %d\nEnter your guess: ", guessed_word, 7 - attempts);
                send(clientData->socket, buffer, (int)strlen(buffer), 0);

                memset(buffer, 0, MAX_BUFFER);
                int recv_size = recv(clientData->socket, buffer, MAX_BUFFER - 1, 0);
                if (recv_size <= 0) {
                    sprintf_s(buffer, MAX_BUFFER, "Error receiving input. Please enter a letter.\n");
                    send(clientData->socket, buffer, (int)strlen(buffer), 0);
                    continue;
                }
                buffer[recv_size] = '\0';

                char* pos;
                if ((pos = strchr(buffer, '\n')) != NULL) *pos = '\0';
                if ((pos = strchr(buffer, '\r')) != NULL) *pos = '\0';

                if (strlen(buffer) == 0) {
                    sprintf_s(buffer, MAX_BUFFER, "No input detected. Please enter a letter.\n");
                    send(clientData->socket, buffer, (int)strlen(buffer), 0);
                    continue;
                }

                char guess = buffer[0];

                if (checkAnswer(word, buffer)) {
                    guessed = 1;
                    break;
                }
                else {
                    int correct_guess = 0;
                    for (int i = 0; i < word_len; i++) {
                        if (word[i] == guess) {
                            guessed_word[i] = guess;
                            correct_guess = 1;
                        }
                    }
                    if (!correct_guess) {
                        attempts++;
                    }
                }

                guessed = 1;
                for (int i = 0; i < word_len; i++) {
                    if (guessed_word[i] == '_') {
                        guessed = 0;
                        break;
                    }
                }

                char* hangmanDrawing = drawHangman(attempts);
                send(clientData->socket, hangmanDrawing, (int)strlen(hangmanDrawing), 0);
            }

            if (guessed) {
                sprintf_s(buffer, MAX_BUFFER, "축하합니다! 단어를 맞췄습니다! 정답 : %s\n", word);
                send(clientData->socket, buffer, (int)strlen(buffer), 0);
            }
            else {
                sprintf_s(buffer, MAX_BUFFER, "행맨이 죽었습니다... 정답은 : %s\n", word);
                send(clientData->socket, buffer, (int)strlen(buffer), 0);
                break;
            }

            free(guessed_word);

            round++;
        }

        clientData->score += round - 1;

        sprintf_s(buffer, MAX_BUFFER, "게임을 다시 하시겠습니까? (y/n): ");
        send(clientData->socket, buffer, (int)strlen(buffer), 0);

        memset(buffer, 0, MAX_BUFFER);
        int recv_size = recv(clientData->socket, buffer, MAX_BUFFER - 1, 0);
        if (recv_size <= 0) {
            sprintf_s(buffer, MAX_BUFFER, "입력을 받을 수 없습니다. 연결을 종료합니다.\n");
            send(clientData->socket, buffer, (int)strlen(buffer), 0);
            break;
        }
        buffer[recv_size] = '\0';

        if (strstr(buffer, "n") != NULL) {
            play_again = 0;
        }
    }

    sprintf_s(buffer, MAX_BUFFER, "Game over! Your final score: %d\n", clientData->score);
    send(clientData->socket, buffer, (int)strlen(buffer), 0);

    SaveScore(clientData->username, clientData->score);
}

// 사전 기능 처리 함수
void handle_dictionary(SOCKET client_socket) {
    char buffer[MAX_BUFFER];
    int choice;

    while (1) {
        sprintf_s(buffer, MAX_BUFFER, "\n--- 단어 사전 프로그램 ---\n1. 단어 검색\n2. 단어 추가\n3. 종료\n선택하세요: ");
        send(client_socket, buffer, strlen(buffer), 0);

        int bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0);
        if (bytes_received <= 0) {
            printf("단어 사전 선택 수신 실패\n");
            closesocket(client_socket);
            return;
        }
        buffer[bytes_received] = '\0';
        choice = atoi(buffer);

        if (choice == 1) {
            char searchWord[MAX_BUFFER];
            sprintf_s(buffer, MAX_BUFFER, "검색할 단어를 입력하세요: ");
            send(client_socket, buffer, strlen(buffer), 0);

            bytes_received = recv(client_socket, searchWord, MAX_BUFFER - 1, 0);
            if (bytes_received <= 0) {
                printf("단어 검색 수신 실패\n");
                closesocket(client_socket);
                return;
            }
            searchWord[bytes_received] = '\0';

            FILE* file = fopen(DICTIONARY_FILE, "r");
            if (file == NULL) {
                sprintf_s(buffer, MAX_BUFFER, "사전 파일을 열 수 없습니다.\n");
                send(client_socket, buffer, strlen(buffer), 0);
                continue;
            }

            char word[MAX_WORD_LENGTH];
            char meaning[MAX_MEANING_LENGTH];
            int found = 0;
            while (fgets(buffer, MAX_BUFFER, file) != NULL) {
                sscanf(buffer, "%s %[^\n]", word, meaning);
                if (strcmp(searchWord, word) == 0) {
                    found = 1;
                    break;
                }
            }
            fclose(file);

            if (found) {
                sprintf_s(buffer, MAX_BUFFER, "%s: %s\n", word, meaning);
            }
            else {
                sprintf_s(buffer, MAX_BUFFER, "단어를 찾을 수 없습니다 : %s\n", searchWord);
            }
            send(client_socket, buffer, strlen(buffer), 0);
        }
        else if (choice == 2) {
            char word[MAX_BUFFER], meaning[MAX_BUFFER];
            sprintf_s(buffer, MAX_BUFFER, "추가할 단어를 입력하세요: ");
            send(client_socket, buffer, strlen(buffer), 0);

            bytes_received = recv(client_socket, word, MAX_BUFFER - 1, 0);
            if (bytes_received <= 0) {
                printf("단어 추가 수신 실패\n");
                closesocket(client_socket);
                return;
            }
            word[bytes_received] = '\0';

            sprintf_s(buffer, MAX_BUFFER, "단어의 뜻을 입력하세요: ");
            send(client_socket, buffer, strlen(buffer), 0);

            bytes_received = recv(client_socket, meaning, MAX_BUFFER - 1, 0);
            if (bytes_received <= 0) {
                printf("단어 뜻 수신 실패\n");
                closesocket(client_socket);
                return;
            }
            meaning[bytes_received] = '\0';

            FILE* file = fopen(DICTIONARY_FILE, "a");
            if (file == NULL) {
                sprintf_s(buffer, MAX_BUFFER, "사전 파일을 열 수 없습니다.\n");
                send(client_socket, buffer, strlen(buffer), 0);
                continue;
            }

            fprintf(file, "%s %s\n", word, meaning);
            fclose(file);

            sprintf_s(buffer, MAX_BUFFER, "추가 완료 %s\n", word);
            send(client_socket, buffer, strlen(buffer), 0);
        }
        else if (choice == 3) {
            sprintf_s(buffer, MAX_BUFFER, "단어 사전 프로그램을 종료합니다.\n");
            send(client_socket, buffer, strlen(buffer), 0);
            break;
        }
        else {
            sprintf_s(buffer, MAX_BUFFER, "잘못된 선택입니다. 다시 시도하세요.\n");
            send(client_socket, buffer, strlen(buffer), 0);
        }
    }
}

// 퀴즈 기능 처리 함수
void handle_quiz(SOCKET client_socket) {
    char buffer[MAX_BUFFER];
    Node* quizWords[10] = { 0 };
    int quizCount = 0, quizIndex = 0, correctCount = 0;

    Node* temp = head;
    int totalWords = 0;
    while (temp != NULL) {
        totalWords++;
        temp = temp->next;
    }

    if (totalWords == 0) {
        sprintf_s(buffer, MAX_BUFFER, "단어 목록이 비어 있습니다.\n");
        send(client_socket, buffer, strlen(buffer), 0);
        return;
    }

    Node** wordsArray = (Node**)malloc(totalWords * sizeof(Node*));
    if (wordsArray == NULL) {
        sprintf_s(buffer, MAX_BUFFER, "메모리 할당 실패.\n");
        send(client_socket, buffer, strlen(buffer), 0);
        return;
    }

    temp = head;
    for (int i = 0; i < totalWords; i++) {
        wordsArray[i] = temp;
        temp = temp->next;
    }

    srand(time(NULL));
    char wordList[MAX_BUFFER * 20] = "오늘의 단어 목록:\n\n";
    int selectedIndices[10];
    int selectedCount = 0;
    while (selectedCount < 10 && selectedCount < totalWords) {
        int randomIndex = rand() % totalWords;
        int alreadySelected = 0;
        for (int i = 0; i < selectedCount; i++) {
            if (selectedIndices[i] == randomIndex) {
                alreadySelected = 1;
                break;
            }
        }
        if (!alreadySelected) {
            selectedIndices[selectedCount] = randomIndex;
            strcat(wordList, wordsArray[randomIndex]->word);
            strcat(wordList, " - ");
            strcat(wordList, wordsArray[randomIndex]->meaning);
            strcat(wordList, "\n");
            quizWords[selectedCount] = wordsArray[randomIndex];
            selectedCount++;
        }
    }
    quizCount = selectedCount;
    free(wordsArray);

    send(client_socket, wordList, strlen(wordList), 0);

    correctCount = 0;
    quizIndex = 0;

    while (quizIndex < quizCount) {
        char quizMsg[MAX_BUFFER * 2];
        snprintf(quizMsg, sizeof(quizMsg), "퀴즈를 시작합니다. 단어의 뜻을 맞춰보세요:\n%s\n정답을 입력하세요: ", quizWords[quizIndex]->meaning);
        send(client_socket, quizMsg, strlen(quizMsg), 0);

        int bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0);
        if (bytes_received <= 0) {
            printf("퀴즈 정답 수신 실패\n");
            closesocket(client_socket);
            return;
        }
        buffer[bytes_received] = '\0';
        printf("Received answer from client: %s\n", buffer);  // 로그 추가
        buffer[strcspn(buffer, "\n")] = '\0';

        if (strlen(buffer) == 0) {
            sprintf_s(buffer, MAX_BUFFER, "No input detected. Please enter a valid input.\n");
            send(client_socket, buffer, strlen(buffer), 0);
            continue;
        }

        if (strcmp(buffer, quizWords[quizIndex]->word) == 0) {
            correctCount++;
            sprintf_s(buffer, MAX_BUFFER, "정답입니다!\n");
        }
        else {
            sprintf_s(buffer, MAX_BUFFER, "틀렸습니다.\n");
        }
        send(client_socket, buffer, strlen(buffer), 0);

        quizIndex++;
    }

    char resultMsg[MAX_BUFFER];
    snprintf(resultMsg, sizeof(resultMsg), "퀴즈가 끝났습니다. 맞힌 개수: %d/%d\n", correctCount, quizCount);
    send(client_socket, resultMsg, strlen(resultMsg), 0);
    printf("Sent quiz result to client.\n");  // 로그 추가
}

// 랭킹 보기 기능 처리 함수
void handle_rank(SOCKET client_socket) {
    char buffer[MAX_BUFFER * 20] = "랭킹:\n\n";
    FILE* file = fopen(RANK_FILE, "r");
    if (file == NULL) {
        sprintf_s(buffer, MAX_BUFFER, "랭크 파일을 열 수 없습니다.\n");
        send(client_socket, buffer, strlen(buffer), 0);
        return;
    }

    char username[50];
    int score;
    struct {
        char username[50];
        int score;
    } scores[MAX_USERS];
    int count = 0;

    while (fscanf(file, "%s %d", username, &score) == 2 && count < MAX_USERS) {
        strcpy(scores[count].username, username);
        scores[count].score = score;
        count++;
    }
    fclose(file);

    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            if (scores[i].score < scores[j].score) {
                int tempScore = scores[i].score;
                scores[i].score = scores[j].score;
                scores[j].score = tempScore;

                char tempUsername[50];
                strcpy(tempUsername, scores[i].username);
                strcpy(scores[i].username, scores[j].username);
                strcpy(scores[j].username, tempUsername);
            }
        }
    }

    for (int i = 0; i < count; i++) {
        char line[MAX_BUFFER];
        sprintf_s(line, MAX_BUFFER, "%s: %d\n", scores[i].username, scores[i].score);
        strcat(buffer, line);
    }

    send(client_socket, buffer, strlen(buffer), 0);
}

// 점수 저장 함수
void SaveScore(const char* username, int score) {
    WaitForSingleObject(hMutex, INFINITE);

    FILE* file = fopen(RANK_FILE, "a");
    if (file == NULL) {
        perror("랭크 파일을 열 수 없습니다.");
        ReleaseMutex(hMutex);
        return;
    }

    fprintf(file, "%s %d\n", username, score);
    fclose(file);

    ReleaseMutex(hMutex);
}

// 단어 파일 로드 함수
void LoadWordsFromFile(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        printf("단어 파일을 열 수 없습니다: %s\n", filename);
        exit(1);
    }

    char word[MAX_WORD_LENGTH];
    char meaning[MAX_MEANING_LENGTH];

    while (fscanf(file, "%s %[^\n]", word, meaning) != EOF) {
        Node* newNode = (Node*)malloc(sizeof(Node));
        if (newNode == NULL) {
            printf("메모리 할당 실패\n");
            exit(1);
        }

        strcpy(newNode->word, word);
        strcpy(newNode->meaning, meaning);
        newNode->next = head;
        head = newNode;
    }

    fclose(file);
}