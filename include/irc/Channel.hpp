/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Channel.hpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: djareno <djareno@student.42madrid.com>     +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/12/09 11:08:12 by djareno           #+#    #+#             */
/*   Updated: 2026/12/10 12:46:36 by djareno          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CHANNEL_HPP
# define CHANNNEL_HPP

#include <string>
#include <vector>

class Channel
{
private:
    std::string         _name;
    std::vector<int>    _members;
    std::vector<int>    _operators;
    std::vector<int>    _invited;
    std::string         _topic;
    std::string         _key;
    int                 _userLimit;

    bool                _inviteOnly;
    bool                _topicRestricted;
    bool                _keyProtected;
    bool                _userLimitEnabled;
    
public:
    Channel(const std::string& name);
    ~Channel();

    const std::string&          getName() const;
    const std::vector<int>&     getMembers() const;
    const std::vector<int>&     getOperators() const;
    const std::string&          getTopic() const;
    const std::string&          getKey() const;
    int                         getUserLimit() const;

    bool                        isInviteOnly() const;
    bool                        isTopicRestricted() const;
    bool                        isKeyProtected() const;
    bool                        isUserLimitEnabled() const;

    void                        addMember(int fd);
    void                        removeMember(int fd);
    bool                        hasMember(int fd) const;

    void                        addOperator(int fd);
    void                        removeOperator(int fd);
    bool                        isOperator(int fd) const;

    void                        addInvite(int fd);
    void                        removeInvite(int fd);
    bool                        isInvited(int fd) const;

    void                        setTopic(const std::string& topic);

    void                        setKey(const std::string& key);

    void                        setUserLimit(int limit);

    void                        setInviteOnly(bool enabled);
    void                        setTopicRestricted(bool enabled);
    void                        setKeyProtected(bool enabled);
    void                        setUserLimitEnabled(bool enabled);
};


#endif