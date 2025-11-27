#include "../utils/hello.h"

char* IPS_PATH = "../../utils/ips.config";

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

char* estado_a_string(t_estado estado) {
	switch (estado) {
		case READY: return "READY";
		case EXEC: return "EXEC";
		case EXIT: return "EXIT";
		default: return "UNKNOWN";
	}
}

// SERVIDORES.C
t_log *logger_recibido;

int iniciar_servidor(char* puerto, t_log* logger, char* ip, char* name) {
	logger_recibido = logger;
	int socket_servidor;
	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &servinfo);

	bool conecto = false;

	for (struct addrinfo *p = servinfo; p != NULL; p = p->ai_next)
	{
		socket_servidor = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
		if (socket_servidor == -1)
			continue;

		int enable = 1;
		if (setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0)
		{
			close(socket_servidor);
			log_error(logger, "setsockopt(SO_REUSEADDR) failed");
			continue;
		}

		if (bind(socket_servidor, p->ai_addr, p->ai_addrlen) == -1)
		{
			close(socket_servidor);
			continue;
		}
		conecto = true;
		break;
	}
	if (!conecto)
	{
		free(servinfo);
		return 0;
	}
	listen(socket_servidor, SOMAXCONN);
	log_info(logger, "Servidor %s escuchando en %s:%s", name, ip, puerto);

	freeaddrinfo(servinfo);
	return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log *logger) {
	int socket_cliente = accept(socket_servidor, NULL, NULL);

	if (socket_cliente == (-1))
	{
		perror("Error al aceptar el cliente");
	}
	
	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}

t_log* iniciar_logger(char *file_name, char *name) {
	t_log *nuevo_logger;
	nuevo_logger = log_create(file_name, name, 1, LOG_LEVEL_INFO); // LOG_LEVEL_TRACE
	if (nuevo_logger == NULL)
	{
		perror("Error creando el log ");
		printf("%s", name);
		exit(EXIT_FAILURE);
	};
	return nuevo_logger;
}

t_config* iniciar_config(char *file_name, char *name) {
	t_config *nuevo_config;
	nuevo_config = config_create(file_name);
	if (nuevo_config == NULL)
	{
		perror("Error creando el config ");
		printf("%s\n", name);
		exit(EXIT_FAILURE);
	};
	return nuevo_config;
}


int crear_conexion(char *ip, char *puerto) {
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	int err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

    if(err == (-1)){
		perror("Error al intentar conectarse al servidor");
	}

	freeaddrinfo(server_info);

	return socket_cliente;
}

void liberar_socket(int socket) {
	close(socket);
}

// Envio de paquetes 
void enviar_handshake(int socket, op_code codigo) {
    t_paquete *paquete = malloc(sizeof(t_paquete));
	
    paquete->codigo_operacion = codigo;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = 0;
    paquete->buffer->stream = NULL;

    void *a_enviar = malloc(sizeof(op_code) + sizeof(uint32_t));
    int offset = 0;

    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));

    if (send(socket, a_enviar, offset, 0) == -1) {
        perror("Error al enviar el handshake");
    }

    free(a_enviar);
    eliminar_paquete(paquete);
}

void crear_buffer(t_paquete *paquete) {
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

t_paquete *crear_paquete_con_codigo_de_operacion(op_code codigo) {
	t_paquete *paquete = malloc(sizeof(t_paquete));
	paquete->codigo_operacion = codigo;
	crear_buffer(paquete);
	return paquete;
}

t_paquete *recibir_paquete(int socket_cliente) {
	t_paquete *paquete = malloc(sizeof(t_paquete));
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->stream = NULL;
	paquete->buffer->size = 0;
	paquete->codigo_operacion = 0;

	if (recv(socket_cliente, &(paquete->buffer->size), sizeof(uint32_t), MSG_WAITALL) != sizeof(uint32_t))
	{
		printf("Error al recibir el tamanio del buffer\n");
		eliminar_paquete(paquete);
		return NULL;
	}

	paquete->buffer->stream = malloc(paquete->buffer->size);

	if (recv(socket_cliente, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL) != paquete->buffer->size)
	{
		printf("Error al recibir el buffer\n");
		eliminar_paquete(paquete);
		return NULL;
	}

	return paquete;
}

int enviar_paquete(t_paquete *paquete, int socket_cliente) {
    // Calcular el tamaño total del mensaje a enviar
    size_t total_size = sizeof(op_code) + sizeof(int) + paquete->buffer->size;

    // Asignar memoria para el buffer que se va a enviar
    void *a_enviar = malloc(total_size);
    if (a_enviar == NULL) {
        perror("Error al asignar memoria para a_enviar");
        return -1;
    }

    int offset = 0;

    // Copiar el código de operación al inicio del buffer
    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);

    // Copiar el tamaño del buffer después del código de operación
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);

    // Copiar el stream de datos al final del buffer
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    // Enviar el buffer a través del socket
    ssize_t bytes_enviados = send(socket_cliente, a_enviar, total_size, 0);
    if (bytes_enviados == -1)
    {
        perror("Error al enviar datos");
		free(a_enviar);
		return -1;
    }

    // Liberar la memoria asignada para a_enviar
    free(a_enviar);
	return 0;
}

void eliminar_paquete(t_paquete *paquete) {
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}

// 1 = true || 0 = false
int recibir_entero(int socket) {
	t_paquete* paquete = recibir_paquete(socket);
	int entero;
	void* stream = paquete->buffer->stream;

	memcpy(&entero, stream, sizeof(int));
	eliminar_paquete(paquete);

	return entero;
}

uint32_t recibir_id(int socket) {
	t_paquete* paquete = recibir_paquete(socket);
	uint32_t entero;
	void* stream = paquete->buffer->stream;

	memcpy(&entero, stream, sizeof(uint32_t));
	eliminar_paquete(paquete);

	return entero;
}


void enviar_respuesta(int socket, t_log* logger, op_code codigo, int rta) {
    t_paquete* paquete = crear_paquete_con_codigo_de_operacion(codigo);

    paquete->buffer->size = sizeof(int);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &rta, sizeof(int));

    if (enviar_paquete(paquete, socket) == -1) {
        log_error(logger, "Error al enviar la respuesta");
    }
    eliminar_paquete(paquete);
}

void enviar_string(int socket, char* string, op_code codigo) {
	t_paquete* paquete = crear_paquete_con_codigo_de_operacion(codigo);
	uint32_t tam_string = strlen(string) + 1;

	paquete->buffer->size = tam_string + sizeof(uint32_t);
	paquete->buffer->stream = malloc(paquete->buffer->size);
	int offset = 0;

	memcpy(paquete->buffer->stream + offset, &tam_string, sizeof(uint32_t));
	offset += sizeof(uint32_t);
	memcpy(paquete->buffer->stream + offset, string, tam_string);

	if (enviar_paquete(paquete, socket) == -1) {
		log_error(logger_recibido, "Error al enviar el string");
	}
	eliminar_paquete(paquete);
}

char* recibir_string(int socket) {
	t_paquete* paquete = recibir_paquete(socket);
	void* stream = paquete->buffer->stream;
	int offset = 0;

	uint32_t tam_string;
	memcpy(&tam_string, stream + offset, sizeof(uint32_t));
	offset += sizeof(uint32_t);

	char* string = malloc(tam_string);
	memcpy(string, stream + offset, tam_string);

	eliminar_paquete(paquete);
	return string;
}

t_list* string_to_array(char** array) {
    t_list* lista_array_fijas = list_create();
    for (int i = 0; array[i] != NULL; i++) {
        int* tam = malloc(sizeof(int));
        *tam = atoi(array[i]);
        list_add(lista_array_fijas, tam);
    }
    return lista_array_fijas;
}