// 클라이언트 코드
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
#include <ws2tcpip.h>

// 서버와 동일한 포트 번호 사용
#define PORT 55555
// 버퍼 크기
#define MAX_BUFFER 1024

// 서버에 연결하는 함수
int connect_to_server(SOCKET* client_socket, const char* ip_address) {
    struct sockaddr_in server_addr;

    *client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (*client_socket == INVALID_SOCKET) {
        printf("소켓 생성 실패, 오류 코드: %d\n", WSAGetLastError());
        return 0;
    }
    printf("클라이언트 소켓 생성 성공\n");

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr(ip_address);

    if (connect(*client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        printf("서버에 연결 실패, 오류 코드: %d\n", WSAGetLastError());
        closesocket(*client_socket);
        return 0;
    }
    printf("서버에 연결 성공\n");

    return 1;
}

// 행맨 게임 플레이 함수
void play_game(SOCKET client_socket) {
    char buffer[MAX_BUFFER];
    int read_size;

    while ((read_size = recv(client_socket, buffer, MAX_BUFFER, 0)) > 0) {
        buffer[read_size] = '\0';
        printf("%s", buffer);

        if (strstr(buffer, "Enter your guess: ") != NULL || strstr(buffer, "게임을 다시 하시겠습니까? (y/n): ") != NULL) {
            while (1) {
                printf("> ");
                fgets(buffer, MAX_BUFFER, stdin);
                buffer[strcspn(buffer, "\n")] = '\0';

                if (strlen(buffer) == 0) {
                    printf("알파벳이나 단어를 입력해주세요.\n");
                }
                else {
                    break;
                }
            }
            send(client_socket, buffer, (int)strlen(buffer), 0);
        }
        else if (strstr(buffer, "Your final score: ") != NULL) {
            break;
        }
    }

    if (read_size == 0) {
        printf("서버와 연결이 끊겼습니다.\n");
    }
    else if (read_size == SOCKET_ERROR) {
        printf("recv failed : %d", WSAGetLastError());
    }
}

// 사전 기능 클라이언트 함수
void dictionary_client(SOCKET client_socket) {
    char buffer[MAX_BUFFER];
    int choice;

    while (1) {
        char bufferDic[MAX_BUFFER];
        int bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0); // 메뉴 수신
        if (bytes_received <= 0) {
            printf("서버 응답 수신 실패\n");
            closesocket(client_socket);
            return;
        }
        buffer[bytes_received] = '\0'; // 버퍼 문자 끝 
        printf("%s", buffer);

        if (strstr(buffer, "요: ") != NULL) {
            printf("> ");
            fgets(bufferDic, MAX_BUFFER, stdin);
            bufferDic[strcspn(bufferDic, "\n")] = '\0'; // 개행 문자 제거

            send(client_socket, bufferDic, strlen(bufferDic), 0);
            choice = atoi(bufferDic);

            if (choice == 3) {
                break;
            }
        }
    }
}

// 퀴즈 기능 클라이언트 함수
void quiz_client(SOCKET client_socket) {
    char buffer[MAX_BUFFER];
    int bytes_received;

    // 퀴즈 진행 부분
    while ((bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0)) > 0) {
        buffer[bytes_received] = '\0'; // 문자열 끝 지정
        printf("%s", buffer);

        if (strstr(buffer, "정답을 입력하세요: ") != NULL) {
            while (1) {  // 유효한 입력을 받을 때까지 반복
                printf("> ");
                memset(buffer, 0, MAX_BUFFER); // 버퍼 초기화
                if (fgets(buffer, MAX_BUFFER, stdin) == NULL) { // 입력을 받지 못하면 에러 메시지 출력
                    printf("잘못된 입력입니다. 다시 입력해주세요!\n");
                    continue;
                }
                buffer[strcspn(buffer, "\n")] = '\0'; // 개행문자 제거

                // 입력 유효성 검사 추가
                if (strlen(buffer) == 0) {
                    printf("입력 값 오류. 다시 입력해주세요!\n");
                }
                else {
                    break;  // 유효한 입력일 경우 루프 종료
                }
            }
            //printf("Sending answer to server: %s\n", buffer);  // 로그 추가
            send(client_socket, buffer, strlen(buffer), 0);
        }
        else if (strstr(buffer, "퀴즈가 끝났습니다.") != NULL) {
            break;
        }
    }

    // 에러 처리
    if (bytes_received <= 0) {
        printf("서버로부터의 데이터 수신 중 오류 발생 또는 연결이 종료되었습니다.\n");
        closesocket(client_socket);
        WSACleanup();
        exit(EXIT_FAILURE);
    }

    // 메뉴 수신 처리
    printf("퀴즈 종료 후 메뉴 수신 대기 중...\n");
    while (1) {
        memset(buffer, 0, MAX_BUFFER); // 버퍼 초기화
        bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0'; // 문자열 끝 지정
            printf("%s", buffer);
            if (strstr(buffer, "선택: ") != NULL) {
                break;
            }
        }
        else {
            printf("서버로부터의 데이터 수신 중 오류 발생 또는 연결이 종료되었습니다.\n");
            closesocket(client_socket);
            WSACleanup();
            exit(EXIT_FAILURE);
        }
    }

    // 메뉴 선택 입력
    while (1) {
        printf("> ");
        memset(buffer, 0, MAX_BUFFER); // 버퍼 초기화
        if (fgets(buffer, MAX_BUFFER, stdin) == NULL) { // 입력을 받지 못하면 에러 메시지 출력
            printf("잘못된 입력입니다. 다시 입력해주세요!\n");
            continue;
        }
        buffer[strcspn(buffer, "\n")] = '\0'; // 개행문자 제거

        // 입력 유효성 검사 추가
        if (strlen(buffer) == 0) {
            printf("입력 값 오류. 다시 입력해주세요!\n");
        }
        else {
            break;  // 유효한 입력일 경우 루프 종료
        }
    }
    //printf("Sending menu choice to server: %s\n", buffer);  // 로그 추가
    send(client_socket, buffer, strlen(buffer), 0);
}

// 랭킹 보기 기능 클라이언트 함수
void rank_client(SOCKET client_socket) {
    char buffer[MAX_BUFFER * 20];
    int bytes_received;

    while ((bytes_received = recv(client_socket, buffer, MAX_BUFFER * 20 - 1, 0)) > 0) {
        buffer[bytes_received] = '\0';
        printf("%s", buffer);

        if (strstr(buffer, "랭킹:\n\n") != NULL) {
            break;
        }
    }
}

// 로그인 및 메인 함수
void LoginMain(const char* ip_address) {
    WSADATA wsaData;
    SOCKET client_socket;
    char buffer[MAX_BUFFER];
    char username[50], password[50];
    int login_success = 0;

    while (!login_success) {
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            printf("WSAStartup 실패, 오류 코드: %d\n", WSAGetLastError());
            return;
        }

        if (!connect_to_server(&client_socket, ip_address)) {
            WSACleanup();
            return;
        }

        printf("사용자 이름 입력: ");
        scanf("%s", username);
        while (getchar() != '\n');  // 입력 버퍼 비우기

        printf("비밀번호 입력: ");
        scanf("%s", password);
        while (getchar() != '\n');  // 입력 버퍼 비우기

        send(client_socket, username, strlen(username) + 1, 0);
        send(client_socket, password, strlen(password) + 1, 0);

        int bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';
            printf("서버: %s\n", buffer);

            if (strstr(buffer, "로그인 성공") != NULL) {
                printf("로그인 성공!\n");
                login_success = 1;

                while (1) {
                    memset(buffer, 0, MAX_BUFFER); // 버퍼 초기화
                    bytes_received = recv(client_socket, buffer, MAX_BUFFER - 1, 0);
                    if (bytes_received > 0) {
                        buffer[bytes_received] = '\0';
                        printf("%s", buffer); // 메뉴 출력

                        if (strstr(buffer, "선택: ") != NULL) {
                            printf("> ");
                            memset(buffer, 0, MAX_BUFFER); // 버퍼 초기화
                            fgets(buffer, MAX_BUFFER, stdin);
                            buffer[strcspn(buffer, "\n")] = '\0'; // 개행문자 제거

                            if (strlen(buffer) == 0) {
                                printf("입력값 오류. 다시 입력해주세요!\n");
                                continue;
                            }

                            send(client_socket, buffer, strlen(buffer), 0);

                            int choice = atoi(buffer);

                            if (choice == 1) {
                                play_game(client_socket);
                            }
                            else if (choice == 2) {
                                quiz_client(client_socket);
                            }
                            else if (choice == 3) {
                                dictionary_client(client_socket);
                            }
                            else if (choice == 4) {
                                rank_client(client_socket);
                            }
                            else if (choice == 5) {
                                printf("프로그램을 종료합니다.\n");
                                closesocket(client_socket);
                                WSACleanup();
                                return;
                            }
                            else {
                                printf("잘못된 선택입니다. 다시 시도하세요.\n");
                            }
                        }
                    }
                    else {
                        printf("서버 응답 수신 실패\n");
                        closesocket(client_socket);
                        WSACleanup();
                        return;
                    }
                }
            }
            else {
                printf("로그인 실패.... 다시 시도하세요.\n");
            }
        }
        else {
            printf("서버로부터 응답을 받지 못했습니다.\n");
        }

        closesocket(client_socket);
        WSACleanup();
    }
}

// 메인 함수
int main() {
    char ip_address[50];

    printf("서버 IP 주소 입력: ");
    scanf("%s", ip_address);

    LoginMain(ip_address);

    return 0;
}