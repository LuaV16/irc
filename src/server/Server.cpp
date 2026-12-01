/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: cdaureo- <cdaureo-@student.42madrid.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/17 17:33:37 by cdaureo-          #+#    #+#             */
/*   Updated: 2026/12/01 17:35:52 by cdaureo-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "irc/Server.hpp"
#include "irc/Client.hpp"
#include "irc/parser.hpp"

volatile sig_atomic_t Server::stopFlag = 0;

/// Request a graceful stop when a shutdown signal arrives. The handler sets a flag so the
/// event loop can close connections outside the signal handler.
void Server::signalHandler(int signum)
{
    (void)signum;
    Server::stopFlag = 1;
}

/// Look up an active client by socket descriptor. Returns NULL for an unknown descriptor.
/// The pointer refers into clientList and can be invalidated by accepting or removing
/// clients.
Client *Server::getClient(int clientFd)
{
    for (size_t i = 0; i < clientList.size(); i++)
    {
        if (clientList[i].getFd() == clientFd)
            return &clientList[i];
    }
    return NULL;
}

/// Create a nonblocking IPv4 listener on port and retain password for PASS checks.
/// Construction prepares the listener for polling and throws a runtime error if socket
/// setup fails. Call runServer() to start serving.
Server::Server(int port, const std::string& password): port(port), password(password)
{
    int reuseAddress = 1;
    sockaddr_in serverAddress = {}; // Structure that holds the server's address information
    struct pollfd pollFd = {};  // Structure for polling the server socket

    serverAddress.sin_family = AF_INET; // IPv4
    serverAddress.sin_addr.s_addr = htonl(INADDR_ANY); // Accepts connections from any IP address
    serverAddress.sin_port = htons(port); // Convert port number to network byte order

    this->serverSocket = socket(AF_INET, SOCK_STREAM, 0); // Creation of server socket (IPv4, TCP, default protocol)
    if (serverSocket == -1)
        throw std::runtime_error("Failed to create socket");

    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuseAddress, sizeof(reuseAddress)) == -1) // Set socket option to reuse address
    {
        close(serverSocket);
        throw std::runtime_error("Failed to set socket option");
    }    
    
    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) == -1) // Bind the socket to the port and address
    {
        close(serverSocket);
        throw std::runtime_error("Failed to bind socket");
    }    

    if (listen(serverSocket, SOMAXCONN) == -1) // Sets the server as a passive socket that will listen for incoming connections
    {
        close(serverSocket);
        throw std::runtime_error("Failed to listen on socket");
    }

    if (fcntl(serverSocket, F_SETFL, O_NONBLOCK) == -1) // Set the socket to non-blocking mode
    {
        close(serverSocket);
        throw std::runtime_error("Failed to set socket to non-blocking mode");
    }

    pollFd.fd = serverSocket; // Set the file descriptor to the server socket
    pollFd.events = POLLIN; // Set the events to listen for incoming connections
    pollFd.revents = 0; // Initialize the returned events to 0

    pollFds.push_back(pollFd); // Add the server socket to the vector of poll file descriptors
}

/// Close the listener and active connections through closeServer(). This also handles
/// destruction after the event loop has already shut down.
Server::~Server()
{
    /// Close the listener and all tracked client sockets, then clear the poll and client
    /// lists. Queued bytes are discarded when their client state is destroyed.
    closeServer();
}   

/// Remove the descriptor from both clientList and the poll set. The caller closes the
/// socket separately. Erasing a vector entry invalidates references to it and to later
/// entries.
void Server::removeClientFd(int clientFd)
{
    for (size_t i = 0; i < clientList.size() ; i++)
    {
        if (clientList[i].getFd() == clientFd)
        {
            clientList.erase(clientList.begin() + i);
            break;
        }
    }
    for (size_t i = 0; i < pollFds.size() ; i++)
    {
        if (pollFds[i].fd == clientFd)
        {
            pollFds.erase(pollFds.begin() + i);
            break;
        }
    }
}

/// Close the listener and all tracked client sockets, then clear the poll and client lists.
/// Queued bytes are discarded when their client state is destroyed.
void Server::closeServer()
{
    for (size_t i = 0; i < clientList.size() ; i++)
    {
        close(clientList[i].getFd());
        std::cout << RED << "[ Client " << clientList[i].getFd() << " disconnected ]" << RESET << std::endl;
    }
    if (serverSocket != -1)
    {
        close(serverSocket);
        std::cout << RED << "[ Server socket closed ]" << RESET << std::endl;
        serverSocket = -1;
    }
    clientList.clear();
    pollFds.clear();
}

/// Call when poll marks the listening socket readable. Accept one connection, set its
/// socket nonblocking and register it for input with fresh client state.
void Server::acceptNewConnection()
{
    Client client;
    int clientFd;
    sockaddr_in clientAddress = {};
    struct pollfd pollFd;
    socklen_t clientAddressLen = sizeof(clientAddress);

    clientFd = accept(serverSocket, (struct sockaddr *) &clientAddress, &clientAddressLen);
    if (clientFd == -1)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK) // No pending connections; this is not an error
            return ;

        if (errno == EINTR) // The accept call was interrupted by a signal; this is not an error
            return ;

        std::cerr << RED << "Error accepting new connection: " << strerror(errno) << RESET << std::endl;
        return ;
    }

    if (fcntl(clientFd, F_SETFL, O_NONBLOCK) == -1) // All connections are set to non-blocking
    {
        close(clientFd);
        throw std::runtime_error("Failed to set client socket to non-blocking mode");
    }

    pollFd.fd = clientFd; // Set the file descriptor to the client socket
    pollFd.events = POLLIN; // Set the events to listen for incoming data
    pollFd.revents = 0; // Initialize the returned events to 0

    client.setFd(clientFd);

    pollFds.push_back(pollFd); // Add the client socket to the vector of poll file descriptors
    clientList.push_back(client); // Add the client to the vector of clients

    std::cout << "New client connected: " << clientFd << std::endl;
}

/// Close an active socket, log reason and remove its client and poll entries. Its nickname
/// becomes available immediately. Discard any pointer to the removed client.
void Server::disconnectClient(int clientFd, const std::string &reason)
{
    std::cout << "[ Client " << clientFd << " disconnected: " << reason << " ]" << std::endl;
    close(clientFd);
    /// Remove the descriptor from both clientList and the poll set. The caller closes the
    /// socket separately. Erasing a vector entry invalidates references to it and to later
    /// entries.
    removeClientFd(clientFd);
}

/// Call on a readable client descriptor. Buffer incoming bytes and process every complete
/// CRLF line in order. EOF or QUIT removes the client, so recheck the descriptor before
/// handling another event for it.
void Server::handleClientData(int clientFd)
{
    char buffer[1024];
    Client *client = getClient(clientFd);
    if (client == NULL)
        return;

    ssize_t bytesRead = recv(clientFd, buffer, sizeof(buffer), 0);
    if (bytesRead == -1)
        return;
    if (bytesRead == 0)
    {
        disconnectClient(clientFd, "Connection closed");
        return;
    }

    client->appendInputBuffer(std::string(buffer, bytesRead));
    while (client->hasCompleteLine())
    {
        IrcMessage message;
        // A line can contain a PASS argument. Keep raw input out of the log.
        if (!parseLine(client->getCompleteLine(), message))
            continue;
        if (message.command == "QUIT")
        {
            std::string reason = message.params.empty() ? "Client Quit" : message.params[0];

            // Erasing the client invalidates this pointer. Return immediately after closing.
            disconnectClient(clientFd, reason);
            return;
        }
        dispatchCommand(*client, message);
    }
}

/// Pass an active client descriptor and a complete IRC reply including its final CRLF. This
/// appends bytes in order and enables POLLOUT. The event loop sends them later. An unknown
/// descriptor has no effect.
void Server::queueClientOutput(int clientFd, const std::string &message)
{
    for (size_t i = 0; i < clientList.size(); i++)
    {
        if (clientList[i].getFd() == clientFd)
        {
            clientList[i].appendOutputBuffer(message);

            for (size_t j = 0; j < pollFds.size(); j++)
            {
                if (pollFds[j].fd == clientFd)
                {
                    pollFds[j].events |= POLLOUT; // Activate POLLOUT to indicate that there's data to send
                    return ;
                }
            }
        }
    }
}

/// Call on a writable client descriptor. Send queued bytes, retaining any suffix after a
/// partial write. An empty queue disables writable events and a send error closes and
/// removes the client.
void Server::handleClientOutput(int clientFd)
{
    Client *client = NULL;
    for (size_t i = 0; i < clientList.size(); i++)
    {
        if (clientList[i].getFd() == clientFd)
        {
            client = &clientList[i];
            break;
        }
    }
    if (client == NULL)
    {
        std::cerr << RED << "Client not found for fd: " << clientFd << RESET << std::endl;
        return ;
    }

    if (!client->getOutputBuffer().empty())
    {
        ssize_t bytesSent = send(clientFd, client->getOutputBuffer().c_str(), client->getOutputBuffer().size(), 0);
        if (bytesSent == -1)
        {
            std::cerr << "Error sending to client " << clientFd << ": " << strerror(errno) << std::endl;
            close(clientFd);
            removeClientFd(clientFd);
            return ;
        }
        client->removeOutputBuffer(static_cast<size_t>(bytesSent)); // Remove the sent data from the output buffer
        if (client->getOutputBuffer().empty())
        {
            for (size_t i = 0; i < pollFds.size(); i++)
            {
                if (pollFds[i].fd == clientFd)
                {
                    pollFds[i].events &= ~POLLOUT; // Stop listening for POLLOUT events if there's no more data to send
                    break;
                }
            }
        }
    }
}

/// Enter the blocking poll loop after construction. It accepts connections and handles
/// ready client sockets until shutdown is requested. It closes the server on normal exit
/// and throws on an unrecoverable poll error.
void Server::runServer()
{

    while (stopFlag == 0)
    {
        int pollResult;

        pollResult = poll(&pollFds[0], pollFds.size(), -1);
        if (pollResult == -1)
        {
            if (errno == EINTR) // Poll was interrupted by a signal, it's not a real error
                continue;
            throw std::runtime_error("Poll failed");
        }
        for (size_t i = 0; i < pollFds.size();)
        {
            pollfd readyPollFd = pollFds[i];

            if (readyPollFd.revents & (POLLHUP | POLLERR | POLLNVAL))
            {
                if (readyPollFd.fd == serverSocket)
                {
                    std::cerr << RED << "Fatal error on server socket" << RESET << std::endl;
                    stopFlag = 1;
                    break;
                }
                close(readyPollFd.fd);
                removeClientFd(readyPollFd.fd);
            }
            else
            {
                if (readyPollFd.revents & POLLIN)
                {
                    if (readyPollFd.fd == serverSocket)
                        acceptNewConnection();
                    else
                        handleClientData(readyPollFd.fd);
                }

                bool stillPresent = false;

                for (size_t j = 0; j < pollFds.size(); j++)
                {
                    if (pollFds[j].fd == readyPollFd.fd)
                    {
                        stillPresent = true;
                        break;
                    }
                }

                if (stillPresent && (readyPollFd.revents & POLLOUT))
                    handleClientOutput(readyPollFd.fd);
            }

            bool stillPresent = false;

            for (size_t j = 0; j < pollFds.size(); j++)
            {
                if (pollFds[j].fd == readyPollFd.fd)
                {
                    stillPresent = true;
                    break;
                }
            }

            if (stillPresent)
                i++;
        }
    }
    /// Close the listener and all tracked client sockets, then clear the poll and client
    /// lists. Queued bytes are discarded when their client state is destroyed.
    closeServer();
}

