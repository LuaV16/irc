NAME = ircserv
SRC = src/main.cpp \
      src/server/Server.cpp \
      src/client/Client.cpp \
      src/commands/Commands.cpp \
      src/parser/parser.cpp \
	  src/channel/Channel.cpp

OBJ = $(SRC:src/%.cpp=build/%.o)
CXX = c++
CPPFLAGS = -Iinclude
CXXFLAGS = -Wall -Wextra -Werror -std=c++98

all: $(NAME)

$(NAME): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ)

build/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/main.o build/server/Server.o build/commands/Commands.o: \
    include/irc/Server.hpp \
    include/irc/Client.hpp \
    include/irc/Channel.hpp

build/channel/Channel.o: include/irc/Channel.hpp

build/client/Client.o: include/irc/Client.hpp

build/parser/parser.o build/server/Server.o build/commands/Commands.o: \
    include/irc/parser.hpp

down:
	rm -rf build

clean:
	rm -f $(OBJ) 

fclean: clean down
	rm -f $(NAME)

re: fclean
	$(MAKE) all

.PHONY: all clean fclean re down
