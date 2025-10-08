#ifndef SERVER_H
#define SERVER_H

#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include "../logging/logging.h"


class Server {
public:
    // Singleton access method
    static Server& getInstance();
    
    // Delete copy constructor and assignment operator to prevent copies
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    
    ~Server();
    void start();
    void stop();
protected:
    SOCKET serverSocket;
    SOCKET clientSocket;
    WSADATA wsaData;
    const int serverPort = 8081;
    const int backlog = 5;
    std::atomic<bool> shouldShutdown{false};

    // Protected constructor for inheritance
    Server();

private:

    void initializeWinsock();
    void createSocket();
    void bindSocket();
    void listenForClients();
    void acceptClient();
    virtual void receiveContinuousData();
    void cleanup();
};

#endif // SERVER_H
