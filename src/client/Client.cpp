#include "irc/Client.hpp"

/// Create state for a newly accepted connection. The descriptor starts at -1, both buffers
/// and names are empty, and password validation, registration and CAP negotiation all start
/// false. Call setFd() after accepting the socket.
Client::Client() : fd(-1), passwordValid(false), registered(false),
    negotiatingCapabilities(false) {}

/// Release the strings and buffers owned by this object. Socket lifetime belongs to Server,
/// which closes the descriptor when the connection ends.
Client::~Client() {}

/// Return whether the latest password comparison succeeded. Registration also requires a
/// nickname and username. Use isRegistered() to authorize commands that need the full
/// handshake.
bool Client::hasValidPassword() const
{
    return passwordValid;
}

/// Return true once the server has completed the registration handshake. Use this in
/// handlers such as PRIVMSG before accepting actions from an authenticated user.
bool Client::isRegistered() const
{
    return registered;
}

/// Return true while the initial CAP handshake is waiting for END. During that interval the
/// server can collect PASS, NICK and USER but must defer the welcome.
bool Client::isNegotiatingCapabilities() const
{
    return negotiatingCapabilities;
}

/// Return a read-only reference to the current nickname, empty until a NICK is accepted.
/// Numeric replies use * when this value is empty.
const std::string &Client::getNickname() const
{
    return nickname;
}

/// Return a read-only reference to the first parameter accepted by USER, empty before it is
/// set. The server uses it in the nick!user@server prefix.
const std::string &Client::getUsername() const
{
    return username;
}

/// Store the boolean result of comparing PASS with the server password. The caller then
/// checks whether the other registration requirements have been met.
void Client::setPasswordValid(bool valid)
{
    passwordValid = valid;
}

/// Mark this connection as registered. completeRegistration() calls this after validating
/// the handshake and before queuing 001, so subsequent checks skip the welcome.
void Client::setRegistered()
{
    registered = true;
}

/// Set true when registration must wait for capability negotiation. On CAP END set false
/// and call completeRegistration() to recheck any credentials already supplied.
void Client::setNegotiatingCapabilities(bool negotiating)
{
    negotiatingCapabilities = negotiating;
}

/// Store the supplied nickname exactly as spelled. The caller checks syntax and ownership
/// before calling and handles any notification of a nickname change.
void Client::setNickname(const std::string &nickname)
{
    this->nickname = nickname;
}

/// Store the username copied from the first USER parameter. The USER handler validates the
/// arguments and checks registration after this update.
void Client::setUsername(const std::string &username)
{
    this->username = username;
}

/// Store the descriptor returned by accept(). Server uses this value to associate poll
/// events and queued replies with the connection. The caller manages the socket lifetime.
void Client::setFd(int fd)
{
    this->fd = fd;
}

/// Return the stored socket descriptor, or -1 before setFd(). Pass it to Server methods
/// such as queueClientOutput() to address this connection.
int Client::getFd() const 
{
    return fd;
}

/// Append exactly the bytes returned by recv(), including any partial IRC line. After
/// appending, use hasCompleteLine() to decide whether the parser has enough input.
void Client::appendInputBuffer(const std::string &input)
{
    inputBuffer += input;
}

/// Return a read-only reference to all unconsumed input, including a partial final line.
/// Use getCompleteLine() when you want to consume a command.
const std::string &Client::getInputBuffer() const
{
    return inputBuffer;
}

/// Return true when at least one CRLF terminator is present. Use this as the loop condition
/// before getCompleteLine() so a fragmented command stays buffered until complete.
bool Client::hasCompleteLine() const
{
    return (inputBuffer.find("\r\n") != std::string::npos); // If "\r\n" is found in the inputBuffer, we have a complete line
}

/// Remove the first line and its CRLF, and return the text before that terminator. Later
/// lines stay buffered. An empty result can mean a blank line or incomplete input. Check
/// hasCompleteLine() first to distinguish them.
std::string Client::getCompleteLine()
{
    size_t end = inputBuffer.find("\r\n");

    if (end == std::string::npos) // std::string::npos means that the substring was not found
        return "";

    std::string line = inputBuffer.substr(0, end);
    inputBuffer.erase(0, end + 2);

    return line;
}

/// Append bytes verbatim after earlier queued output. Command handlers should use
/// Server::queueClientOutput(), which also arranges a writable event for the socket.
void Client::appendOutputBuffer(const std::string &output)
{
    outputBuffer += output;
}

/// Return a read-only reference to the bytes awaiting transmission, in send order. After a
/// successful write, pass the actual byte count to removeOutputBuffer().
const std::string &Client::getOutputBuffer() const
{
    return outputBuffer;
}

/// Consume the first n queued bytes after a write. A partial write leaves the unsent suffix
/// in order. A count at least as large as the buffer clears it.
void Client::removeOutputBuffer(size_t n)
{
    if (n >= outputBuffer.size())
        outputBuffer.clear();
    else
        outputBuffer.erase(0, n);
}
