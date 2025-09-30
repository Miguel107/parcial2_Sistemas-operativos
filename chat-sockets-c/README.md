Parcial 2 - Sistemas operativos
Equipo de Trabajo

Miguel Angel Arcila Cifuentes

Alejandro Carmona Salinas

Camila Martinez Montoya

Introducción

Este proyecto implementa un sistema de chat en tiempo real basado en el modelo cliente-servidor, programado en C y utilizando colas de mensajes de System V como mecanismo de comunicación entre procesos (IPC). El servidor central gestiona múltiples salas de chat, crea y administra colas de mensajes para cada sala, y retransmite los mensajes recibidos a todos los clientes de la misma sala.

El objetivo es comprender y aplicar conceptos de comunicación entre procesos, concurrencia y sincronización en Linux, a partir del uso de primitivas del sistema operativo sin recurrir a sockets TCP/IP.

Desarrollo

La estrategia de desarrollo fue dividir el proyecto en pasos claros y hacer pruebas constantes en cada etapa. Primero diseñamos y probamos el servidor central, que mantiene la cola global y crea dinámicamente las colas de cada sala. Luego implementamos el cliente, capaz de enviar solicitudes al servidor, unirse a salas y recibir mensajes. Para manejar concurrencia en el cliente, utilizamos fork(), dividiendo el proceso en un lector (escucha de mensajes) y un emisor (entrada de usuario).

Servidor

Cola de mensajes global

Creada con msgget(GLOBAL_KEY, IPC_CREAT|0600).

Recibe solicitudes JOIN y EXIT.

Gestión de salas

Cada sala se asocia a una nueva cola de mensajes creada por el servidor.

Mantiene una lista de procesos miembros.

Unión y salida de clientes

JOIN: agrega al cliente a la lista de la sala y responde con la key de esa cola.

EXIT: elimina al cliente de la lista de la sala.

Retransmisión de mensajes

El servidor escucha mensajes en cada sala.

Reenvía a todos los miembros de la sala excepto al remitente.


Cliente

Conexión inicial

Envía un JOIN a la cola global indicando nombre y sala.

Recibe la key de la sala como respuesta.

Concurrencia cliente

Usa fork():

Proceso hijo: escucha mensajes de la sala (filtra por mtype = pid propio).

Proceso padre: lee entrada de usuario y envía mensajes.

Envío de mensajes

Se mandan con msgsnd() a la cola de la sala usando mtype=1.

Comando especial exit

Notifica al servidor y cierra el proceso de escucha.

Despliegue

Entorno local: pruebas en Linux (WSL/Ubuntu).

El servidor puede ejecutarse en una terminal y múltiples clientes en terminales adicionales.

Se probó el sistema creando diferentes salas y confirmando que los mensajes se mantienen aislados entre ellas.

Aspectos Logrados y Aprendizajes

• Comunicación en tiempo real entre múltiples procesos usando IPC
• Manejo de colas de mensajes de System V (global y por sala)
• Implementación de múltiples salas de chat con usuarios independientes
• Uso de fork() para separar procesos lectores y emisores
• Comprensión práctica de concurrencia, sincronización y mecanismos de IPC en Linux

¿Cómo ejecutar el código?
1. Prerrequisitos

Instalar:

Git

GCC

Make

2. Clonar el repositorio
git clone https://github.com/Miguel107/parcial2_Sistemas-operativos
cd chat-sockets-c

3. Compilar
make o make -f MakeFile

4. Ejecutar el servidor

En una terminal nueva:

./bin/server


Deberías ver:

Servidor de chat iniciado. Esperando clientes...

5. Ejecutar clientes

Abre una o más terminales adicionales y lanza:

./bin/client Maria
join General
say Hola a todos en General!

./bin/client Juan
join General
say Hola María!

./bin/client Camila
join Deportes
say ¿Alguien vio el partido del América?

6. Probar la comunicación

Los mensajes enviados en una sala solo son recibidos por los clientes de esa sala.

Ejemplo: María y Juan se ven en General, mientras Camila solo interactúa en Deportes.

7. Detener todo

En cada cliente, escribe:

exit


En la terminal del servidor, presiona:

Ctrl + C

Conclusiones

Este proyecto nos ha permitido adquirir experiencia práctica en:

Programación de aplicaciones concurrentes usando IPC.

Manejo de colas de mensajes en Linux.

Gestión de múltiples salas y usuarios en paralelo.

Los principales retos superados incluyeron la correcta identificación de clientes por pid, la gestión dinámica de salas y la concurrencia en el cliente. De esta manera, consolidamos conceptos de comunicación entre procesos, concurrencia y sincronización.