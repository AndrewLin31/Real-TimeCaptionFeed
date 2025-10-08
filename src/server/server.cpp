#include "server.h"
#include <string>

#define MODULE "SERVER"

Server& Server::getInstance() {
    static Server instance;
    return instance;
}

Server::Server() {
}

void Server::start() {
    shouldShutdown.store(false);
    initializeWinsock();
    createSocket();
    bindSocket();
    listenForClients();
    
    // Check for shutdown before accepting
    if (!shouldShutdown.load()) {
        acceptClient();
        
        // Check for shutdown before receiving data
        if (!shouldShutdown.load()) {
            receiveContinuousData();
        }
    }
    
    cleanup();
}

Server::~Server() {
    // Destructor implementation
    cleanup();
}

void Server::initializeWinsock() {
    //WSAStartup
    int wserr;
    WORD wVersionRequested = MAKEWORD(2,2);
    wserr = WSAStartup(wVersionRequested, &wsaData);
    if(wserr != 0){
        logMsg(MODULE, LogLevel::LOG_ERROR, "WSAStartup failed with error: " + std::to_string(wserr));
    } else {
        logMsg(MODULE, LogLevel::LOG_INFO, "The Winsock dll found");
        logMsg(MODULE, LogLevel::LOG_INFO, "The status: " + std::string(wsaData.szSystemStatus));
    }
}

void Server::createSocket() {
    //socket creation
    serverSocket = INVALID_SOCKET;
    serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if(serverSocket == INVALID_SOCKET){
        logMsg(MODULE, LogLevel::LOG_ERROR, "Error at socket(): " + std::to_string(WSAGetLastError()));
        WSACleanup();
        exit(0);
    } else {
        logMsg(MODULE, LogLevel::LOG_INFO, "socket is OK!");
    }
}

void Server::bindSocket() {
    //bind socket
    sockaddr_in service;
    service.sin_family = AF_INET;
    service.sin_addr.s_addr = INADDR_ANY; //use all available interfaces
    service.sin_port = htons(serverPort);
    if(bind(serverSocket, (SOCKADDR*)&service, sizeof(service)) == SOCKET_ERROR){
        logMsg(MODULE, LogLevel::LOG_ERROR, "bind() failed: " + std::to_string(WSAGetLastError()));
        closesocket(serverSocket);
        WSACleanup();
        exit(0);
    } else {
        logMsg(MODULE, LogLevel::LOG_INFO, "bind() is OK!");
    }
}

void Server::listenForClients() {
    //listen for clients
    if(listen(serverSocket, backlog) == SOCKET_ERROR){
        logMsg(MODULE, LogLevel::LOG_ERROR, "Error listening on socket: " + std::to_string(WSAGetLastError()));
        closesocket(serverSocket);
        WSACleanup();
        exit(0);
    } else {
        logMsg(MODULE, LogLevel::LOG_INFO, "Listening on socket...");
    }
}
void Server::acceptClient() {
    //accept client connection
    logMsg(MODULE, LogLevel::LOG_INFO, "Waiting for client to connect...");
    logMsg(MODULE, LogLevel::LOG_INFO, "Server listening on port: " + std::to_string(serverPort));
    
    clientSocket = INVALID_SOCKET;
    
    // Set server socket to non-blocking mode
    u_long mode = 1;
    if (ioctlsocket(serverSocket, FIONBIO, &mode) != 0) {
        logMsg(MODULE, LogLevel::LOG_ERROR, "Failed to set non-blocking mode: " + std::to_string(WSAGetLastError()));
        return;
    }
    
    // Poll for incoming connections while checking shutdown flag
    while (!shouldShutdown.load()) {
        clientSocket = accept(serverSocket, NULL, NULL);
        
        if (clientSocket != INVALID_SOCKET) {
            // Successfully accepted a connection
            logMsg(MODULE, LogLevel::LOG_INFO, "Client connected successfully!");
            
            // Set client socket back to blocking mode for data transfer
            mode = 0;
            ioctlsocket(clientSocket, FIONBIO, &mode);
            return;
        }
        
        int error = WSAGetLastError();
        if (error != WSAEWOULDBLOCK) {
            // Real error occurred
            logMsg(MODULE, LogLevel::LOG_ERROR, "accept failed: " + std::to_string(error));
            return;
        }
        
        // No connection pending, sleep briefly and check again
        Sleep(100); // 100ms sleep
    }
    
    if (shouldShutdown.load()) {
        logMsg(MODULE, LogLevel::LOG_INFO, "Server shutdown requested during accept");
    }
}

void Server::receiveContinuousData() {
    const int bufferSize = 512;
    char recvbuf[bufferSize];
    int bytesReceived;

    while(!shouldShutdown.load()) {
        bytesReceived = recv(clientSocket, recvbuf, bufferSize, 0);
        if(bytesReceived > 0) {
            std::cout << "Received " << bytesReceived << " bytes: ";
            std::cout.write(recvbuf, bytesReceived);
            std::cout << std::endl;
        } else if(bytesReceived == 0) {
            logMsg(MODULE, LogLevel::LOG_INFO, "Connection closing...");
            break;
        } else {
            int error = WSAGetLastError();
            if (error == WSAECONNRESET || error == WSAECONNABORTED) {
                logMsg(MODULE, LogLevel::LOG_INFO, "Client disconnected");
            } else {
                logMsg(MODULE, LogLevel::LOG_ERROR, "recv failed: " + std::to_string(error));
            }
            break;
        }
    }
    
    if (shouldShutdown.load()) {
        logMsg(MODULE, LogLevel::LOG_INFO, "Server shutdown requested during data reception");
    }
}

void Server::stop() {
    logMsg(MODULE, LogLevel::LOG_INFO, "Server stop requested");
    
    // Signal shutdown
    shouldShutdown.store(true);
    
    // Close client socket if connected
    if (clientSocket != INVALID_SOCKET) {
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
    }
    
    // Close server socket to interrupt any pending accept calls
    if (serverSocket != INVALID_SOCKET) {
        closesocket(serverSocket);
        serverSocket = INVALID_SOCKET;
    }
}

void Server::cleanup() {
    //cleanup
    closesocket(clientSocket);
    closesocket(serverSocket);
    WSACleanup();
}
