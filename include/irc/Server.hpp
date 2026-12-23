#ifndef SERVER_HPP
# define SERVER_HPP

# include "irc/Client.hpp"
# include "irc/Channel.hpp"
# include <sys/socket.h> // For socket functions and structures
# include <netinet/in.h> // For sockaddr_in struct
# include <string>
# include <cstring>
# include <stdexcept>
# include <poll.h> // For pollfd struct
# include <fcntl.h> // For fcntl function
# include <unistd.h>
# include <vector>
# include <iostream>
# include <csignal>
# include <cerrno>
# include <stdlib.h>
# include <cctype>
# include <sstream>
# include <algorithm>
#include <set>


# define GRE "\033[1;32m"
# define RED "\033[0;31m"
# define RESET "\033[0m"

struct IrcMessage;

class Server {
    public:
        /// Create a nonblocking IPv4 listener on port and retain password for PASS checks.
        /// Construction prepares the listener for polling and throws a runtime error if
        /// socket setup fails. Call runServer() to start serving.
        Server(int port, const std::string& password);
        /// Close the listener and active connections through closeServer(). This also
        /// handles destruction after the event loop has already shut down.
        ~Server();

        /// Enter the blocking poll loop after construction. It accepts connections and
        /// handles ready client sockets until shutdown is requested. It closes the server
        /// on normal exit and throws on an unrecoverable poll error.
        void runServer();
        /// Call when poll marks the listening socket readable. Accept one connection, set
        /// its socket nonblocking and register it for input with fresh client state.
        void acceptNewConnection();
        /// Request a graceful stop when a shutdown signal arrives. The handler sets a flag
        /// so the event loop can close connections outside the signal handler.
        static void signalHandler(int signum);
        /// Call on a readable client descriptor. Buffer incoming bytes and process every
        /// complete CRLF line in order. EOF or QUIT removes the client, so recheck the
        /// descriptor before handling another event for it.
        void handleClientData(int clientFd);
        /// Call on a writable client descriptor. Send queued bytes, retaining any suffix
        /// after a partial write. An empty queue disables writable events and a send error
        /// closes and removes the client.
        void handleClientOutput(int clientFd);
        /// Remove the descriptor from both clientList and the poll set. The caller closes
        /// the socket separately. Erasing a vector entry invalidates references to it and
        /// to later entries.
        void removeClientFd(int clientFd);
        /// Pass an active client descriptor and a complete IRC reply including its final
        /// CRLF. This appends bytes in order and enables POLLOUT. The event loop sends them
        /// later. An unknown descriptor has no effect.
        void queueClientOutput(int clientFd, const std::string &message);
        /// Close the listener and all tracked client sockets, then clear the poll and
        /// client lists. Queued bytes are discarded when their client state is destroyed.
        void closeServer();
        /// Look up an active client by socket descriptor. Returns NULL for an unknown
        /// descriptor. The pointer refers into clientList and can be invalidated by
        /// accepting or removing clients.
        Client *getClient(int clientFd);
    private:
        int port;
        int serverSocket;
        std::string password;
        std::vector<pollfd> pollFds;
        std::vector<Client> clientList;
        std::vector<Channel> channelList;
        static std::string clientPrefix(const Client &client);
        static bool sameIrcName(const std::string &first, const std::string &second);
        /// Close an active socket, log reason and remove its client and poll entries. Its
        /// nickname becomes available immediately. Discard any pointer to the removed
        /// client.
        void disconnectClient(int clientFd, const std::string &reason);
        /// Pass a nonempty nickname to search all connected clients, including those still
        /// registering. Returns a borrowed pointer to the matching client or NULL. Look it
        /// up again after clientList changes.
        Client *findClientByNickname(const std::string &nickname);
        /// Pass a parsed message and its originating client. The uppercase command selects
        /// PASS, NICK, USER, CAP, PING or direct PRIVMSG. Other commands are ignored here.
        /// The read loop handles QUIT separately because it removes the client.
        void dispatchCommand(Client &client, const IrcMessage &message);
        /// Pass the recipient, a three-digit code such as "401", and the remaining IRC
        /// parameters including the colon before trailing text. The helper supplies the
        /// server prefix, recipient nickname or *, and final CRLF before queuing the reply.
        void sendNumeric(const Client &client, const std::string &code,
            const std::string &params);
        /// Call after accepting PASS, NICK or USER, and again after CAP END. When all
        /// credentials are ready and negotiation has ended, mark the client registered and
        /// queue 001 once. Earlier calls leave the client waiting.
        void completeRegistration(Client &client);
        /// Handle a parsed CAP request. LS and LIST return empty capability lists, REQ with
        /// a list returns NAK, and END resumes registration. Missing or invalid subcommands
        /// produce 461 or 410.
        void handleCap(Client &client, const IrcMessage &message);
        /// Compare the first argument with the server password. A mismatch records failure
        /// and returns 464. A match rechecks registration. Missing arguments return 461 and
        /// registered clients receive 462.
        void handlePass(Client &client, const IrcMessage &message);
        /// Validate the requested spelling and check whether another connection owns an
        /// equivalent name. Errors 431, 432 and 433 report a missing, invalid or occupied
        /// nick. On a registered rename, notify the client using its old prefix before
        /// storing the new spelling.
        void handleNick(Client &client, const IrcMessage &message);
        /// Expect USER <username> <mode> <unused> :<real name>. Store the first parameter
        /// and recheck registration. Missing parameters return 461 and a client that has
        /// already registered receives 462.
        void handleUser(Client &client, const IrcMessage &message);
        /// Accept PING before or after registration and echo the first parameter as the
        /// trailing PONG token. For example, PING :two words preserves both words. A
        /// missing or empty token returns 409.
        void handlePing(const Client &client, const IrcMessage &message);
        /// Expect PRIVMSG <nickname> :<text> from a registered sender. Successful delivery
        /// queues the original text for the recipient with the sender's stored prefix.
        /// Errors go to the sender: 451 for missing registration, 411 for a missing
        /// recipient, 412 for empty text, or 401 for an unknown nickname.
        void handlePrivmsg(const Client &client, const IrcMessage &message);

        Channel *findChannel(const std::string& name);
        void    removeChannel(const std::string& name);
        void    broadcastToChannel(Channel& channel, const std::string& message, int excludeFd);

        void handleJoin(Client& client, const IrcMessage& message);
        void handlePart(Client& client, const IrcMessage& message);
        void handleChannelPrivmsg(Client& client, const IrcMessage& message);
        void handleKick(Client& client, const IrcMessage& message);
        void handleInvite(Client& client, const IrcMessage& message);
        void handleTopic(Client& client, const IrcMessage& message);
        void handleMode(Client& client, const IrcMessage& message);
        
        static volatile sig_atomic_t stopFlag; // Flag to indicate when to stop the server
};

#endif
