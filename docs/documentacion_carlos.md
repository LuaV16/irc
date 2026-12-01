# Guía de defensa de Carlos Daureo — ft_irc

Tu parte empieza cuando el servidor recibe bytes de un cliente y termina cuando deja preparada una respuesta para el destinatario. Para defenderla, te conviene seguir **un comando real** desde que entra hasta que sale. Con ese recorrido puedes explicar el parser, las clases, los parámetros y por qué algunas funciones están en `Client` y otras en `Server`.

## Cliente de referencia

Usamos **Irssi 1.4.5** como cliente de referencia. Abrimos dos sesiones, una para Ana y otra para Luis, y comprobamos el registro, la entrega de un mensaje privado y la desconexión de Ana mientras Luis seguía conectado. Esta prueba también guio la implementación del registro: Irssi enviaba `CAP LS 302` antes de identificarse y necesitaba una respuesta para continuar con `PASS`, `NICK` y `USER`. [Prueba con Irssi](../README.md#test-with-irssi)

## 1. Dónde está cada cosa

| Archivo | Qué encontrarás | Qué cambió |
|---|---|---|
| [src/main.cpp](../src/main.cpp) | Valida el puerto y arranca `Server` con el puerto y la contraseña. | Ya existía. Lo moví y actualicé los `#include`. |
| [Client.hpp](../include/irc/Client.hpp) y [Client.cpp](../src/client/Client.cpp) | El estado de **una conexión**. | Ya guardaban el descriptor y los búferes. Añadí la identidad y el estado de registro. |
| [Server.hpp](../include/irc/Server.hpp) y [Server.cpp](../src/server/Server.cpp) | La red, los clientes conectados y el bucle de `poll()`. | Modifiqué la lectura para despachar comandos y añadí la desconexión por `QUIT`. |
| [parser.hpp](../include/irc/parser.hpp) y [parser.cpp](../src/parser/parser.cpp) | La estructura `IrcMessage` y la función `parseLine()`. | El parser ya funcionaba. Reutilicé su resultado y documenté cómo usarlo. |
| [Commands.cpp](../src/commands/Commands.cpp) | Registro, respuestas numéricas, búsqueda por nick, `PING` y mensajes privados. | Es el archivo de implementación nuevo. Sus funciones principales son métodos de `Server`. |
| [Makefile](../Makefile) | Compilación con C++98. | Actualicé las rutas, los objetos en `build/` y las dependencias explícitas de las cabeceras. |

## 2. Cómo explicar el recorrido de `PING`

Empieza la defensa con `PING :prueba`. Puedes probarlo antes del registro y seguir todo el recorrido con un solo cliente.

1. **`poll()` avisa de que un socket tiene datos.** El bucle llama a `handleClientData(clientFd)`. `clientFd` es un `int` porque el sistema operativo identifica cada socket abierto mediante un descriptor entero. El servidor usa `getClient(clientFd)` para encontrar el objeto `Client` asociado.
2. **`recv()` entrega bytes.** TCP puede entregar `PI` en una lectura y `NG :prueba\r\n` en otra. También puede entregar dos comandos juntos. Por eso cada cliente tiene su propio `inputBuffer`. `appendInputBuffer()` añade exactamente los bytes recibidos.
3. **`getCompleteLine()` extrae un comando.** El `while (client->hasCompleteLine())` comprueba si llegó `\r\n`. Cuando lo encuentra, extrae la primera línea, quita el terminador y deja el resto en el búfer. El `while` permite procesar varios comandos recibidos juntos.
4. **`parseLine()` interpreta la línea.** Para `PING :prueba`, produce `command == "PING"` y `params[0] == "prueba"`. El `:` marca el comienzo del último parámetro. Así, `PING :dos palabras` conserva `dos palabras` como un solo valor.
5. **`handlePing()` construye la respuesta.** `dispatchCommand()` selecciona el método según el comando. El resultado que se encola es `:ircserv PONG ircserv :prueba\r\n`.
6. **El bucle de red envía la respuesta.** `queueClientOutput()` añade la línea al `outputBuffer` del destinatario y activa `POLLOUT`. Cuando el socket admite escritura, `handleClientOutput()` llama a `send()`. Si consigue enviar solo una parte, elimina únicamente esos bytes y conserva el resto para la siguiente escritura.

**¿Por qué hacen falta dos búferes?** El de entrada conserva comandos que aún están llegando y el de salida conserva respuestas que aún se están enviando. Ambos pertenecen a cada cliente porque cada conexión avanza a su propio ritmo.

## 3. Por qué las funciones reciben esos parámetros

Estas tres firmas resumen casi todas las decisiones de la implementación.

```cpp
bool parseLine(const std::string &line, IrcMessage &message);
void handleNick(Client &client, const IrcMessage &message);
void queueClientOutput(int clientFd, const std::string &message);
```

| Parámetro o retorno | Por qué se usa |
|---|---|
| `const std::string &line` | El parser necesita leer la línea. `&` evita copiar la cadena al llamar y `const` impide modificarla a través de ese parámetro. |
| `IrcMessage &message` | Es el resultado del parser. Se pasa por referencia para que el llamador reciba el comando, el prefijo opcional y los parámetros en su propio objeto. |
| `bool` de `parseLine()` | Indica si se pudo extraer un comando. Una línea vacía devuelve `false` y el servidor puede pasar a la siguiente. |
| `Client &client` en `handleNick()` | El cambio de nickname tiene que hacerse sobre el cliente guardado en `clientList`. Si se pasara por valor, se cambiaría una copia. |
| `const IrcMessage &message` | El handler consulta lo que escribió el usuario. Recibe una referencia de solo lectura porque el parser ya ha separado los campos. |
| `int clientFd` en `queueClientOutput()` | Identifica **a quién** se envía la respuesta. En un `PING` es el remitente. En un `PRIVMSG` correcto es el destinatario. |
| `const std::string &message` en `queueClientOutput()` | Aquí `message` ya es la línea IRC terminada en `\r\n`. La función la recibe por referencia y copia sus bytes al búfer para que sigan disponibles después de volver al llamador. |

**¿Por qué `getClient()` devuelve `Client *` y los handlers reciben `Client &`?** La búsqueda puede fallar, y el puntero permite devolver `NULL`. Una vez comprobado que existe el cliente, el handler recibe una referencia porque necesita trabajar con un cliente válido.

## 4. Cómo funciona el registro

`Client` guarda cinco datos nuevos. Cada uno responde a una pregunta distinta. [Client.hpp](../include/irc/Client.hpp)

| Campo | Qué representa |
|---|---|
| `passwordValid` | ¿Coincidió el `PASS` recibido con la contraseña del servidor? Basta guardar el resultado de la comparación. |
| `nickname` | ¿Con qué nombre encuentran los demás a este cliente? Por ejemplo, `Ana`. |
| `username` | ¿Qué nombre de usuario indicó con `USER`? Se usa en el prefijo de los mensajes, por ejemplo `Ana!ana@ircserv`. |
| `registered` | ¿Completó ya el registro? Permite autorizar `PRIVMSG` y enviar la bienvenida una sola vez. |
| `negotiatingCapabilities` | ¿Pidió el cliente negociar extensiones con `CAP` y sigue pendiente `CAP END`? Mientras esté activo, se pospone la bienvenida. |

Imagina que Ana envía estas tres líneas.

```text
PASS prueba
NICK Ana
USER ana 0 * :Ana Daureo
```

- **`handlePass()`** compara `params[0]` con la contraseña que `Server` recibió al arrancar. Si falla, guarda `false` y responde `464`. Si coincide, guarda `true`.
- **`handleNick()`** comprueba que `Ana` tenga un formato válido y busca si otro cliente ya lo usa. La comparación aplica las equivalencias de IRC, de modo que `Ana` y `aNA` colisionan. Si está ocupado devuelve `433`. Hace falta consultar `Server` porque la disponibilidad depende de **todos los clientes conectados**.
- **`handleUser()`** espera cuatro parámetros. En el ejemplo son `ana`, `0`, `*` y `Ana Daureo`. Para esta parte del proyecto se guarda el primero, `ana`, como `username`.
- **`completeRegistration()`** se llama después de aceptar cada dato. Cuando la contraseña es válida, ambos nombres están configurados y ha terminado cualquier negociación `CAP`, marca `registered = true` y encola `001`. Si Ana cambia de nick más tarde, esa marca impide repetir la bienvenida.

**¿Por qué centralizar la comprobación?** Porque cualquiera de esos comandos puede aportar el último dato pendiente. Al tener una única función, todos aplican las mismas condiciones y solo hay un lugar que emite `001`.

**¿Por qué apareció `CAP` si el plan original empezaba por `PASS`?** Lo vimos al probar con Irssi 1.4.5. Empezó con `CAP LS 302` y esperó respuesta antes de enviar las credenciales. El servidor le comunica que la lista de extensiones está vacía. Irssi responde `CAP END` y continúa con `PASS`, `NICK` y `USER`. Esa decisión salió de una prueba con el cliente real. [Commands.cpp](../src/commands/Commands.cpp)

## 5. Qué ocurre cuando Ana escribe a Luis

```text
PRIVMSG Luis :hola, ¿qué tal?
```

El parser entrega `params[0] == "Luis"` y `params[1] == "hola, ¿qué tal?"`. `handlePrivmsg()` recibe también el `Client` de Ana, porque el servidor conoce el socket desde el que llegó la línea. A partir de ahí comprueba, en este orden:

| Comprobación | Respuesta si falla |
|---|---|
| ¿Está registrada Ana? | `451` |
| ¿Indicó un destinatario? | `411` |
| ¿Hay texto para enviar? | `412` |
| ¿Existe ese nick en `clientList`? | `401` |

Si hay un error, `sendNumeric()` prepara la respuesta para **Ana**. Si todo es correcto, `clientPrefix()` construye el prefijo con la identidad guardada en su conexión y se encola esta línea para **Luis**:

```text
:Ana!ana@ircserv PRIVMSG Luis :hola, ¿qué tal?
```

Aquí se ve por qué `Commands.cpp` contiene métodos de `Server`. Para entregar un mensaje hacen falta el estado de Ana, la lista en la que buscar a Luis y la cola de salida de Luis. El archivo agrupa esa lógica de comandos y la cabecera `Server.hpp` declara los métodos de la clase. [Commands.cpp](../src/commands/Commands.cpp)

## 6. Por qué `QUIT` se trata en `Server.cpp`

Esta es la modificación de `Server` que más merece la pena entender. `handleClientData()` está recorriendo líneas mientras conserva un `Client *` que apunta a un elemento de `std::vector<Client>`. Al recibir `QUIT :hasta luego`, llama a `disconnectClient()`, que registra el motivo, cierra el socket y retira al cliente de los vectores.

**En cuanto se borra ese elemento, el puntero deja de ser válido.** Por eso aparece un `return` inmediatamente después. Si el mismo paquete contenía `QUIT` seguido de otro comando, el bucle termina antes de intentar leer de nuevo el cliente eliminado. Y como la búsqueda de nick recorre los clientes que siguen en `clientList`, el nickname queda libre al retirar a su propietario. [Server.cpp](../src/server/Server.cpp)

Para la defensa, el orden más claro es **mostrar un `PING` partido, registrar a Ana y Luis, enviar un mensaje y cerrar Ana con `QUIT`**. Con esas cuatro acciones puedes enseñar por qué existen los búferes, cómo se completa el registro, cómo se decide el destinatario y por qué hay que abandonar el bucle al desconectar. Tienes los comandos de la demostración y el detalle de lo que ya existía en estos dos documentos. [Prueba con Irssi](../README.md) · [Cambios sobre el código anterior](changes-to-existing-code.md)
