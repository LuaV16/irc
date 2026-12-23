/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Channel.cpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: djareno <djareno@student.42madrid.com>     +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/12/09 11:08:39 by djareno           #+#    #+#             */
/*   Updated: 2026/12/14 10:51:19 by djareno          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#include "irc/Channel.hpp"
#include <algorithm>


//Constructor and destructor
Channel::Channel(const std::string& name): _name(name), _userLimit(0), _inviteOnly(false), _topicRestricted(false), _keyProtected(false), _userLimitEnabled(false)
{}

Channel::~Channel(){}
//Getters
const std::string& Channel::getName() const
{
    return (_name);
}

const std::vector<int>& Channel::getMembers() const
{
    return _members;
}

const std::vector<int>& Channel::getOperators() const
{
    return _operators;
}

const std::string& Channel::getTopic() const
{
    return _topic;
}

const std::string& Channel::getKey() const
{
    return _key;
}

int Channel::getUserLimit() const
{
    return _userLimit;
}

bool Channel::isInviteOnly() const
{
    return _inviteOnly;
}

bool Channel::isTopicRestricted() const
{
    return _topicRestricted;
}

bool Channel::isKeyProtected() const
{
    return _keyProtected;
}

bool Channel::isUserLimitEnabled() const
{
    return _userLimitEnabled;
}

//Members
void Channel::addMember(int fd)
{
    if(!hasMember(fd))
        _members.push_back(fd);
}

void Channel::removeMember(int fd)
{
    std::vector<int>::iterator it;

    it = std::find(_members.begin(), _members.end(), fd);

    if(it != _members.end())
        _members.erase(it);
    
    removeOperator(fd);
    removeInvite(fd);
}

bool Channel::hasMember(int fd) const
{
    return std::find(_members.begin(), _members.end(), fd) != _members.end();
}

//Operators
void Channel::addOperator(int fd)
{
    if(hasMember(fd) && !isOperator(fd))
        _operators.push_back(fd);
}

void Channel::removeOperator(int fd)
{
    std::vector<int>::iterator it;

    it = std::find(_operators.begin(), _operators.end(), fd);
    if(it != _operators.end())
        _operators.erase(it);
}

bool Channel::isOperator(int fd) const
{
    return std::find(_operators.begin(), _operators.end(), fd) != _operators.end();
}

//Invites
void Channel::addInvite(int fd)
{
    if(!isInvited(fd))
        _invited.push_back(fd);
}

void Channel::removeInvite(int fd)
{
    std::vector<int>::iterator it;

    it = std::find(_invited.begin(), _invited.end(), fd);

    if (it != _invited.end())
        _invited.erase(it);
}

bool Channel::isInvited(int fd) const
{
    return std::find(_invited.begin(), _invited.end(), fd)
        != _invited.end();
}

//Setters
void Channel::setTopic(const std::string& topic)
{
    _topic = topic;
}
void Channel::setKey(const std::string& key)
{
    _key = key;
}

void Channel::setUserLimit(int limit)
{
    _userLimit = limit;
}

void Channel::setInviteOnly(bool enabled)
{
    _inviteOnly = enabled;
}

void Channel::setTopicRestricted(bool enabled)
{
    _topicRestricted = enabled;
}

void Channel::setKeyProtected(bool enabled)
{
    _keyProtected = enabled;
}

void Channel::setUserLimitEnabled(bool enabled)
{
    _userLimitEnabled = enabled;
}