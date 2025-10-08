#include "streamServer.h"
#include <iostream>
#include <string>

#define MODULE "STREAM_SERVER"

void StreamServer::receiveContinuousData() {
    const int bufferSize = 512;
    char recvbuf[bufferSize];
    int bytesReceived;
    std::string lineBuffer; // Buffer to accumulate partial lines

    logMsg(MODULE, LogLevel::LOG_INFO, "Starting continuous data reception and processing...");

    while(!shouldShutdown.load()) {
        bytesReceived = recv(clientSocket, recvbuf, bufferSize - 1, 0); // Leave space for null terminator
        
        if(bytesReceived > 0) {
            // Null-terminate the received data
            recvbuf[bytesReceived] = '\0';
            
            // Add received data to line buffer
            lineBuffer.append(recvbuf, bytesReceived);
            
            // Process complete lines (with \n)
            size_t pos = 0;
            while((pos = lineBuffer.find('\n')) != std::string::npos) {
                std::string line = lineBuffer.substr(0, pos);
                
                // Remove carriage return if present (handle CRLF)
                if(!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                
                // Skip empty lines
                if(!line.empty()) {
                    logMsg(MODULE, LogLevel::LOG_DEBUG, "Processing line: " + line);
                    
                    // Process the line through StreamEventHandler
                    std::string result = myStreamEventHandler.processJsonLine(line);
                    
                    // Output the result if it's not empty
                    if(!result.empty()) {
                        logMsg(MODULE, LogLevel::LOG_INFO, "Emitting: " + result);
                        std::cout << result << std::endl;
                        std::cout.flush(); // Explicit flush to ensure immediate output
                        
                        // Send result back to client
                        sendResponseToClient(result + "\n");
                    }
                }
                
                // Remove processed line from buffer
                lineBuffer.erase(0, pos + 1);
            }
            
            // If no newline found but we have data, try to process it as JSON
            if(!lineBuffer.empty() && lineBuffer.find('\n') == std::string::npos) {
                // Check if it looks like complete JSON (ends with '}')
                if(lineBuffer.back() == '}') {
                    logMsg(MODULE, LogLevel::LOG_DEBUG, "Processing JSON without newline: " + lineBuffer);
                    
                    std::string result = myStreamEventHandler.processJsonLine(lineBuffer);
                    if(!result.empty()) {
                        logMsg(MODULE, LogLevel::LOG_INFO, "Emitting: " + result);
                        std::cout << result << std::endl;
                        std::cout.flush(); // Explicit flush to ensure immediate output
                        
                        // Send result back to client
                        sendResponseToClient(result + "\n");
                    }

                    lineBuffer.clear();
                }
            }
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
        logMsg(MODULE, LogLevel::LOG_INFO, "Stream server shutdown requested during data reception");
    }
    
    // Process any remaining data in buffer
    if(!lineBuffer.empty()) {
        logMsg(MODULE, LogLevel::LOG_DEBUG, "Processing final line: " + lineBuffer);
        std::string result = myStreamEventHandler.processJsonLine(lineBuffer);
        if(!result.empty()) {
            logMsg(MODULE, LogLevel::LOG_INFO, "Emitting final: " + result);
            std::cout << result << std::endl;
            std::cout.flush(); // Explicit flush for final output
            
            // Send final result back to client
            sendResponseToClient(result + "\n");
        }
    }
}

void StreamServer::sendResponseToClient(const std::string &response) {
    send(clientSocket, response.c_str(), response.size(), 0);
}

