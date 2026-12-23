*This project has been created as part of the 42 curriculum by cdaureo-, lvargas-, djareno.*

# ft_irc

## Description

This C++98 IRC server handles multiple TCP connections through one nonblocking poll loop. Carlos Daureo's part covers client registration, line parsing, server replies, direct messages and disconnection. Section IV.1 of the subject describes the authentication and private messaging requirements. Irssi is the team's reference client. [Project subject](docs/en.subject.pdf)

## Instructions

Run `make`, then `./ircserv 6667 prueba`. The two arguments set the listening port and connection password. The Makefile lists source files in `SRC`, writes objects under `build/` and tracks header dependencies explicitly. Use `make clean` to remove objects, `make fclean` to remove the executable as well, or `make re` to rebuild.

### Test with Irssi

1. Open two terminals and start `irssi --noconnect` in each.
2. Connect Luis with `/connect -notls 127.0.0.1 6667 prueba Luis`. Use the same command with `Ana` in the second terminal. Each client should see one welcome.
3. From Ana, send `/msg Luis hello, how are you?`. Luis should receive the whole sentence.
4. From Ana, enter `/quit see you later`. From Luis, enter `/nick Ana` to verify that Luis is still connected and Ana's nickname is available again.

Irssi 1.4.5 completed registration, direct messaging and disconnection in testing. It sent `CAP LS 302`, followed by `CAP END`, `PASS`, `NICK` and `USER` after the capability reply. An empty `JOIN` and a user `MODE <nick> +i` also appeared in the trace.

## How a command travels through the server

1. **Read.** The entry point validates the arguments and starts the server. When poll reports readable data, the server appends the bytes to the client's input buffer. A partial line stays there until its terminating CRLF arrives. Two complete lines in one read are processed separately. [Entry point](src/main.cpp) · [Server](src/server/Server.cpp)
2. **Parse.** The parser reads an optional prefix, uppercases the command and splits its parameters. In `PRIVMSG Luis :hello, how are you?`, the first parameter is `Luis` and the second is `hello, how are you?`. The colon introduces the final parameter and preserves its spaces. [Message structure](include/irc/parser.hpp) · [Parser](src/parser/parser.cpp)
3. **Update state.** Each connection owns its descriptor, buffers, nickname, username and three flags for password validation, registration and capability negotiation. A new connection starts with empty names and all three flags clear. [Client header](include/irc/Client.hpp) · [Client implementation](src/client/Client.cpp)
4. **Reply.** Command handlers enqueue complete IRC lines through `queueClientOutput()`. Numeric replies include the server name, three-digit code, recipient nickname (or `*` before nickname selection), parameters and CRLF. On a writable event, the server sends queued bytes and keeps any unsent suffix for the next event. [Server interface](include/irc/Server.hpp) · [Command handlers](src/commands/Commands.cpp)

## Commands and replies

| Command | What the server does |
| --- | --- |
| `PING :token` | Echoes the token in `PONG`, even before registration. A missing token returns `409`. |
| `PASS password` | Compares the argument with the server password and stores the result. A mismatch returns `464`. |
| `NICK Ana` | Checks the nickname syntax and looks for an existing owner using IRC case folding. Errors are `431` for a missing name, `432` for invalid syntax and `433` for a collision. A registered client changing its nick receives a NICK message with its old prefix. |
| `USER ana 0 * :Ana` | Requires four parameters and stores the first as the username. Missing parameters for USER or PASS return `461`. Repeating either command after registration returns `462`. |
| `CAP` | LS and LIST return empty capability lists. REQ with a capability list returns NAK. END resumes registration. Missing and invalid subcommands return `461` and `410` respectively. |
| `PRIVMSG Luis :hello there` | Checks registration (`451`), recipient argument (`411`), message text (`412`) and nickname lookup (`401`). On success, Luis receives the text with the sender's stored identity, for example `:Ana!ana@ircserv PRIVMSG Luis :hello there`. |
| `QUIT :see you later` | Logs the supplied reason, or uses `Client Quit` when omitted. Closes the connection and releases the nickname. |

After a successful PASS, NICK or USER, `completeRegistration()` checks all three requirements. If capability negotiation is active, it waits for CAP END. It marks the client registered before queuing `001`, so later nickname changes do not send another welcome.

The channel component can reuse the parsed parameters and registration state. Channel delivery and notifications for nickname changes and departures are integration points for that component.

## Resources

The protocol references describe message framing, command parameters and capability negotiation. [RFC 2812](https://www.rfc-editor.org/rfc/rfc2812) · [IRCv3 capability negotiation](https://ircv3.net/specs/extensions/capability-negotiation.html)

AI assistance was used for the registration and command implementation, repository layout, local TCP and Irssi checks, and English documentation. The change record identifies the files and functions affected. [Changes to existing code](docs/changes-to-existing-code.md)
