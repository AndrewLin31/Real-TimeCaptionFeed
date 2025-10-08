#ifndef STREAMSERVER_H
#define STREAMSERVER_H

#include "server.h"
#include "../eventHandler/streamEventHandler.h"

class StreamServer : public Server {
public:
    StreamServer() = default;
    void resetStreamHandler() { myStreamEventHandler.reset(); }
private:
    StreamEventHandler myStreamEventHandler;
    void receiveContinuousData() override;
    void sendResponseToClient(const std::string &response);
};

#endif // STREAMSERVER_H
