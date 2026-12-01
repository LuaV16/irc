#include "irc/Server.hpp"
#include "irc/parser.hpp"

namespace
{
    const std::string serverName = "ircserv";

    /// Return whether c is an ASCII letter or one of the IRC punctuation characters
    /// permitted at the start of a nickname. validNickname() also uses this rule for
    /// subsequent characters.
    bool isNicknameLetter(char c)
    {
        static const std::string special = "[]\\`_^{|}";
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
            || special.find(c) != std::string::npos;
    }

    /// Return false for an empty name or invalid first character. Later characters may
    /// additionally be digits or hyphens. Check ownership separately before assigning a
    /// valid name.
    bool validNickname(const std::string &nickname)
    {
        if (nickname.empty() || !isNicknameLetter(nickname[0]))
            return false;
        for (size_t i = 1; i < nickname.size(); i++)
        {
            char c = nickname[i];
            if (!isNicknameLetter(c) && !(c >= '0' && c <= '9') && c != '-')
                return false;
        }
        return true;
    }

    /// Return the comparison form of one IRC nickname character. Uppercase letters and the
    /// punctuation equivalents used by IRC compare alike. Keep the original spelling for
    /// replies.
    char foldNicknameChar(char c)
    {
        if (c >= 'A' && c <= 'Z')
            return c + ('a' - 'A');
        if (c == '[' || c == '\\' || c == ']' || c == '^')
            return c + ('{' - '[');
        return c;
    }

    /// Compare two complete nicknames using IRC character equivalence. Use this comparison
    /// for both collision checks and recipient lookup so Ana and ana refer to one client.
    bool sameNickname(const std::string &first, const std::string &second)
    {
        if (first.size() != second.size())
            return false;
        for (size_t i = 0; i < first.size(); i++)
        {
            if (foldNicknameChar(first[i]) != foldNicknameChar(second[i]))
                return false;
        }
        return true;
    }

    /// Build the wire prefix :nick!user@ircserv from the stored client identity. The result
    /// includes its leading colon and is ready to prepend to a NICK or PRIVMSG line.
    std::string clientPrefix(const Client &client)
    {
        return ":" + client.getNickname() + "!" + client.getUsername()
            + "@" + serverName;
    }
}

/// Pass a nonempty nickname to search all connected clients, including those still
/// registering. Returns a borrowed pointer to the matching client or NULL. Look it up again
/// after clientList changes.
Client *Server::findClientByNickname(const std::string &nickname)
{
    for (size_t i = 0; i < clientList.size(); i++)
    {
        if (sameNickname(clientList[i].getNickname(), nickname))
            return &clientList[i];
    }
    return NULL;
}

/// Pass the recipient, a three-digit code such as "401", and the remaining IRC parameters
/// including the colon before trailing text. The helper supplies the server prefix,
/// recipient nickname or *, and final CRLF before queuing the reply.
void Server::sendNumeric(const Client &client, const std::string &code,
    const std::string &params)
{
    const std::string &nick = client.getNickname();
    /// Pass an active client descriptor and a complete IRC reply including its final CRLF.
    /// This appends bytes in order and enables POLLOUT. The event loop sends them later. An
    /// unknown descriptor has no effect.
    queueClientOutput(client.getFd(), ":" + serverName + " " + code + " "
        + (nick.empty() ? "*" : nick) + " " + params + "\r\n");
}

/// Call after accepting PASS, NICK or USER, and again after CAP END. When all credentials
/// are ready and negotiation has ended, mark the client registered and queue 001 once.
/// Earlier calls leave the client waiting.
void Server::completeRegistration(Client &client)
{
    // All registration commands share this check so the welcome is sent once.
    if (client.isRegistered() || client.isNegotiatingCapabilities()
        || !client.hasValidPassword()
        || client.getNickname().empty() || client.getUsername().empty())
        return;
    client.setRegistered();
    /// Pass the recipient, a three-digit code such as "401", and the remaining IRC
    /// parameters including the colon before trailing text. The helper supplies the server
    /// prefix, recipient nickname or *, and final CRLF before queuing the reply.
    sendNumeric(client, "001", ":Welcome to the IRC network " + client.getNickname());
}

/// Handle a parsed CAP request. LS and LIST return empty capability lists, REQ with a list
/// returns NAK, and END resumes registration. Missing or invalid subcommands produce 461 or
/// 410.
void Server::handleCap(Client &client, const IrcMessage &message)
{
    if (message.params.empty())
    {
        sendNumeric(client, "461", "CAP :Not enough parameters");
        return;
    }

    // Irssi asks for capabilities before registering. Advertise an empty list
    // and resume registration when the client sends CAP END.
    const std::string &subcommand = message.params[0];
    if (subcommand == "END")
    {
        client.setNegotiatingCapabilities(false);
        completeRegistration(client);
        return;
    }
    if ((subcommand == "LS" || subcommand == "REQ") && !client.isRegistered())
        client.setNegotiatingCapabilities(true);

    const std::string &nick = client.getNickname();
    const std::string reply = ":" + serverName + " CAP " + (nick.empty() ? "*" : nick);
    if (subcommand == "LS" || subcommand == "LIST")
        queueClientOutput(client.getFd(), reply + " " + subcommand + " :\r\n");
    else if (subcommand == "REQ" && message.params.size() > 1)
        queueClientOutput(client.getFd(), reply + " NAK :" + message.params[1] + "\r\n");
    else
        sendNumeric(client, "410", subcommand + " :Invalid CAP command");
}

/// Compare the first argument with the server password. A mismatch records failure and
/// returns 464. A match rechecks registration. Missing arguments return 461 and registered
/// clients receive 462.
void Server::handlePass(Client &client, const IrcMessage &message)
{
    if (client.isRegistered())
        sendNumeric(client, "462", ":You may not reregister");
    else if (message.params.empty())
        sendNumeric(client, "461", "PASS :Not enough parameters");
    else
    {
        client.setPasswordValid(message.params[0] == password);
        if (!client.hasValidPassword())
            sendNumeric(client, "464", ":Password incorrect");
        else
            completeRegistration(client);
    }
}

/// Validate the requested spelling and check whether another connection owns an equivalent
/// name. Errors 431, 432 and 433 report a missing, invalid or occupied nick. On a
/// registered rename, notify the client using its old prefix before storing the new
/// spelling.
void Server::handleNick(Client &client, const IrcMessage &message)
{
    if (message.params.empty() || message.params[0].empty())
    {
        sendNumeric(client, "431", ":No nickname given");
        return;
    }
    const std::string &nick = message.params[0];
    if (!validNickname(nick))
    {
        sendNumeric(client, "432", nick + " :Erroneous nickname");
        return;
    }
    Client *owner = findClientByNickname(nick);
    if (owner != NULL && owner != &client)
    {
        sendNumeric(client, "433", nick + " :Nickname is already in use");
        return;
    }
    // Use the old nickname in the prefix so the client can identify the rename.
    if (client.isRegistered() && nick != client.getNickname())
        queueClientOutput(client.getFd(), clientPrefix(client) + " NICK :" + nick + "\r\n");
    client.setNickname(nick);
    /// Call after accepting PASS, NICK or USER, and again after CAP END. When all
    /// credentials are ready and negotiation has ended, mark the client registered and
    /// queue 001 once. Earlier calls leave the client waiting.
    completeRegistration(client);
}

/// Expect USER <username> <mode> <unused> :<real name>. Store the first parameter and
/// recheck registration. Missing parameters return 461 and a client that has already
/// registered receives 462.
void Server::handleUser(Client &client, const IrcMessage &message)
{
    if (client.isRegistered())
        sendNumeric(client, "462", ":You may not reregister");
    else if (message.params.size() < 4 || message.params[0].empty())
        sendNumeric(client, "461", "USER :Not enough parameters");
    else
    {
        client.setUsername(message.params[0]);
        completeRegistration(client);
    }
}

/// Accept PING before or after registration and echo the first parameter as the trailing
/// PONG token. For example, PING :two words preserves both words. A missing or empty token
/// returns 409.
void Server::handlePing(const Client &client, const IrcMessage &message)
{
    if (message.params.empty() || message.params[0].empty())
        sendNumeric(client, "409", ":No origin specified");
    else
        queueClientOutput(client.getFd(), ":" + serverName + " PONG "
            + serverName + " :" + message.params[0] + "\r\n");
}

/// Expect PRIVMSG <nickname> :<text> from a registered sender. Successful delivery queues
/// the original text for the recipient with the sender's stored prefix. Errors go to the
/// sender: 451 for missing registration, 411 for a missing recipient, 412 for empty text,
/// or 401 for an unknown nickname.
void Server::handlePrivmsg(const Client &client, const IrcMessage &message)
{
    if (!client.isRegistered())
    {
        sendNumeric(client, "451", ":You have not registered");
        return;
    }
    if (message.params.empty() || message.params[0].empty())
    {
        sendNumeric(client, "411", ":No recipient given (PRIVMSG)");
        return;
    }
    if (message.params.size() < 2 || message.params[1].empty())
    {
        sendNumeric(client, "412", ":No text to send");
        return;
    }
    // Channel delivery can branch here before the direct nickname lookup.
    const std::string &target = message.params[0];
    Client *recipient = findClientByNickname(target);
    if (recipient == NULL)
    {
        sendNumeric(client, "401", target + " :No such nick/channel");
        return;
    }
    /// Pass an active client descriptor and a complete IRC reply including its final CRLF.
    /// This appends bytes in order and enables POLLOUT. The event loop sends them later. An
    /// unknown descriptor has no effect.
    queueClientOutput(recipient->getFd(), clientPrefix(client) + " PRIVMSG "
        + recipient->getNickname() + " :" + message.params[1] + "\r\n");
}

/// Pass a parsed message and its originating client. The uppercase command selects PASS,
/// NICK, USER, CAP, PING or direct PRIVMSG. Other commands are ignored here. The read loop
/// handles QUIT separately because it removes the client.
void Server::dispatchCommand(Client &client, const IrcMessage &message)
{
    if (message.command == "PASS")
        handlePass(client, message);
    else if (message.command == "NICK")
        handleNick(client, message);
    else if (message.command == "USER")
        handleUser(client, message);
    else if (message.command == "PING")
        handlePing(client, message);
    else if (message.command == "PRIVMSG")
        handlePrivmsg(client, message);
    else if (message.command == "CAP")
        handleCap(client, message);
}
