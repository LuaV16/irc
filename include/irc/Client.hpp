#ifndef CLIENT_HPP
# define CLIENT_HPP

# include <vector>
# include <poll.h>
# include <string>

class Client {
    public:
        /// Create state for a newly accepted connection. The descriptor starts at -1, both
        /// buffers and names are empty, and password validation, registration and CAP
        /// negotiation all start false. Call setFd() after accepting the socket.
        Client();
        /// Release the strings and buffers owned by this object. Socket lifetime belongs to
        /// Server, which closes the descriptor when the connection ends.
        ~Client();

        /// Store the descriptor returned by accept(). Server uses this value to associate
        /// poll events and queued replies with the connection. The caller manages the
        /// socket lifetime.
        void setFd(int fd);
        /// Append exactly the bytes returned by recv(), including any partial IRC line.
        /// After appending, use hasCompleteLine() to decide whether the parser has enough
        /// input.
        void appendInputBuffer(const std::string &input);
        /// Append bytes verbatim after earlier queued output. Command handlers should use
        /// Server::queueClientOutput(), which also arranges a writable event for the
        /// socket.
        void appendOutputBuffer(const std::string &output);

        /// Return the stored socket descriptor, or -1 before setFd(). Pass it to Server
        /// methods such as queueClientOutput() to address this connection.
        int getFd() const;
        /// Return a read-only reference to all unconsumed input, including a partial final
        /// line. Use getCompleteLine() when you want to consume a command.
        const std::string &getInputBuffer() const;
        /// Return a read-only reference to the bytes awaiting transmission, in send order.
        /// After a successful write, pass the actual byte count to removeOutputBuffer().
        const std::string &getOutputBuffer() const;
        /// Consume the first n queued bytes after a write. A partial write leaves the
        /// unsent suffix in order. A count at least as large as the buffer clears it.
        void removeOutputBuffer(size_t n);

        /// Return true when at least one CRLF terminator is present. Use this as the loop
        /// condition before getCompleteLine() so a fragmented command stays buffered until
        /// complete.
        bool hasCompleteLine() const;
        /// Remove the first line and its CRLF, and return the text before that terminator.
        /// Later lines stay buffered. An empty result can mean a blank line or incomplete
        /// input. Check hasCompleteLine() first to distinguish them.
        std::string getCompleteLine();

        /// Return whether the latest password comparison succeeded. Registration also
        /// requires a nickname and username. Use isRegistered() to authorize commands that
        /// need the full handshake.
        bool hasValidPassword() const;
        /// Return true once the server has completed the registration handshake. Use this
        /// in handlers such as PRIVMSG before accepting actions from an authenticated user.
        bool isRegistered() const;
        /// Return true while the initial CAP handshake is waiting for END. During that
        /// interval the server can collect PASS, NICK and USER but must defer the welcome.
        bool isNegotiatingCapabilities() const;
        /// Return a read-only reference to the current nickname, empty until a NICK is
        /// accepted. Numeric replies use * when this value is empty.
        const std::string &getNickname() const;
        /// Return a read-only reference to the first parameter accepted by USER, empty
        /// before it is set. The server uses it in the nick!user@server prefix.
        const std::string &getUsername() const;
        /// Store the boolean result of comparing PASS with the server password. The caller
        /// then checks whether the other registration requirements have been met.
        void setPasswordValid(bool valid);
        /// Mark this connection as registered. completeRegistration() calls this after
        /// validating the handshake and before queuing 001, so subsequent checks skip the
        /// welcome.
        void setRegistered();
        /// Set true when registration must wait for capability negotiation. On CAP END set
        /// false and call completeRegistration() to recheck any credentials already
        /// supplied.
        void setNegotiatingCapabilities(bool negotiating);
        /// Store the supplied nickname exactly as spelled. The caller checks syntax and
        /// ownership before calling and handles any notification of a nickname change.
        void setNickname(const std::string &nickname);
        /// Store the username copied from the first USER parameter. The USER handler
        /// validates the arguments and checks registration after this update.
        void setUsername(const std::string &username);
    private:
        int fd;
        std::string inputBuffer;
        std::string outputBuffer;
        // Store the result of PASS validation rather than the supplied password.
        bool passwordValid;
        bool registered;
        bool negotiatingCapabilities;
        std::string nickname;
        std::string username;
};

#endif
