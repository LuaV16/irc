/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   parser.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: cdaureo- <cdaureo-@student.42madrid.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/17 17:08:40 by cdaureo-          #+#    #+#             */
/*   Updated: 2026/11/17 17:55:48 by cdaureo-         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "irc/parser.hpp"
namespace ParserUtils
{
    /// Advance position past consecutive ASCII spaces. On return it points to the next
    /// token, or to line.size() if only spaces remain.
    void skipSpaces(const std::string &line, std::string::size_type &position)
    {
        while (position < line.size() && line[position] == ' ')
            position++;
    }
    /// Starting at position, return the text up to the next space or end of line. Leave
    /// position at that boundary so the caller can skip separators before reading again.
    std::string readWord(const std::string &line, std::string::size_type &position)
    {
        std::string::size_type start = position;
        while (position < line.size() && line[position] != ' ')
            position++;
        return line.substr(start, position - start);
    }
    /// Normalize ASCII letters in the supplied command in place so handlers can compare
    /// against uppercase names. Apply this to the command alone to preserve parameter
    /// spelling.
    void upperCaseCommand(std::string &command)
    {
        for (std::string::size_type i = 0; i < command.size(); i++)
        {
            if (command[i] >= 'a' && command[i] <= 'z')
                command[i] = command[i] - 'a' + 'A';
        }
           
    }
}
/// Pass one complete line with its CRLF removed. On success, message contains the optional
/// prefix without its colon, the uppercase command and its parameters. A colon starting a
/// parameter preserves the rest as one string, including spaces. Each call resets the
/// previous result. If it returns false, skip this line.
bool parseLine(const std::string &line, IrcMessage &message)
{
    std::string::size_type i = 0;
    message.prefix.clear();
    message.command.clear();
    message.params.clear();
    ParserUtils::skipSpaces(line, i);
    if (line.size() == i)
        return false;
    if (line[i] == ':')
    {
        i++;
        message.prefix = ParserUtils::readWord(line,i);
        if (message.prefix.empty())
            return false;
        ParserUtils::skipSpaces(line, i);
    }
    message.command = ParserUtils::readWord(line,i);
        if (message.command.empty())
            return false;
    ParserUtils::upperCaseCommand(message.command);
    while(line.size() > i)
    {
        ParserUtils::skipSpaces(line, i);
        if (i == line.size())
            break;
        if (line[i] == ':')
        {
            message.params.push_back(line.substr(i + 1));
            break;
        }
        message.params.push_back(ParserUtils::readWord(line, i));
    }
    return true;
}
