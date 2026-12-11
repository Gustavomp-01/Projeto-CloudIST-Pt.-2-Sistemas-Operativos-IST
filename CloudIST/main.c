#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>


#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "filesystem.h"
#include "../common/protocol.h"


// Corre os comandos de um ficheiroc (fd) até chegar ao fim (EOC)
// static void processar_comandos(DataCenter *dc, int fd){
// 	while(1){
// 		switch (get_next_command(fd)){
// 			case CMD_DEFINE: {
// 				VMType vmtype;
	
// 				if (parse_define(fd, &vmtype) != 0) {
// 					fprintf(stderr, "Invalid define command. See H (help) for usage.\n");
// 					continue;
// 				}
	
// 				if(datacenter_define_VM(dc, &vmtype) != 0){
// 					fprintf(stderr, "Failed to define VM.\n");
// 					continue;
// 				}
	
// 				printf("VM successfully defined!\n");
	
// 				break;
// 			}
	
// 			case CMD_RESERVE: {
// 				Reservation reservation = {0};
	
// 				size_t num_items = parse_reserve(fd, &reservation, MAX_RESERVATIONS_ITEMS);
	
// 				if (num_items == 0) {
// 					fprintf(stderr, "Invalid reserve command. See H (help) for usage.\n");
// 					continue;
// 				}
	
// 				if (datacenter_reserve(dc, &reservation) != 0) {
// 					fprintf(stderr, "Failed to reserve VMs.\n");
// 					continue;
// 				}
	
// 				printf("Reservation made successfully!\n");
	
// 				break;
// 			}
	
// 			case CMD_EXECUTE:
// 				char id[MAX_STRING_SIZE];
	
// 				if(parse_execute(fd, id) != 0){
// 					fprintf(stderr, "Invalid execute command. See H (help) for usage.\n");
// 					continue;
// 				}
	
// 				if (datacenter_execute(dc, id) != 0) {
// 					fprintf(stderr, "Failed to execute reservation.\n");
// 					continue;
// 				}
	
// 				printf("Finished reservation execution!\n");
	
// 				break;
	
// 			case CMD_LIST:
// 				if (datacenter_list(dc) != 0) {
// 					fprintf(stderr, "Failed to list VMs.\n");
// 					continue;
// 				}
	
// 				break;
	
// 			case CMD_WAIT:
// 				unsigned int delay;
	
// 				if(parse_wait(fd, &delay) != 0){
// 					fprintf(stderr, "Invalid wait command. See H (help) for usage.\n");
// 					continue;
// 				}
	
// 				datacenter_wait(delay);
// 				break;
	
// 			case CMD_INVALID:
// 				fprintf(stderr, "Invalid Command. See H (help) for usage.\n");
// 				break;
	
// 			case CMD_HELP:
// 				printf(
// 					"Spaces between arguments are allowed, but not after command end.\n"
// 					"Available commands:\n"
// 					" D <VM_TYPE_ID> <INPUT_FOLDER> <EXECUTABLE_PATH> <RAM_NEEDED> <DISK_NEEDED> <VCPU_NEEDED_COUNT>\n"
// 					" R <RESERVATION_ID> [<VM_TYPE_ID> <COUNT> <SERVER_ID>]+\n"
// 					" A <RESERVATION_ID>\n"
// 					" L\n"
// 					" E <DELAY_MS>\n"
// 					" H\n"
// 				);
// 				break;
	
// 			case CMD_EMPTY:
// 				break;
	
// 			case EOC: // Endo of comands
// 				return;
// 		}
// 	}

// }

static void atender_sessao(DataCenter *dc, int fd_pipe_pedidos, int fd_pipe_respostas, unsigned int client_id){

	int contador_reservas = 0;

	while(1){
		// Leitura do OP_CODE
		char OP_CODE;

		int result_read_OPCODE = read_all(fd_pipe_pedidos, &OP_CODE, 1); // O terceiro argumento size é 1 por que o OP_CODE tem tamanho 1

		if (result_read_OPCODE < 0){
			fprintf(stderr, "Failed to read the OP_CODE\n");
			return;
		}

		if (result_read_OPCODE == 0){
			fprintf(stdout,"Nothing more to read on the OP_CODE\n");
			return;
		}

		switch (OP_CODE){
			case DISCONNECT:
				printf("Client %u disconnected\n", client_id);
				return;

			case DEFINE: {

				VMType vmtype;
				int result_read_IdVm = read_all(fd_pipe_pedidos, vmtype.id, sizeof(vmtype.id));
				int result_read_inputfolder = read_all(fd_pipe_pedidos, vmtype.input_folder, sizeof(vmtype.input_folder));
				int result_read_execpath = read_all(fd_pipe_pedidos, vmtype.exec_path, sizeof(vmtype.exec_path));
				int result_read_ram = read_all(fd_pipe_pedidos, &vmtype.required.ram, sizeof(vmtype.required.ram));
				int result_read_disk = read_all(fd_pipe_pedidos, &vmtype.required.disk, sizeof(vmtype.required.disk));
				int result_read_cpu = read_all(fd_pipe_pedidos, &vmtype.required.cpu, sizeof(vmtype.required.cpu));

				if(result_read_IdVm != 1 || 
					result_read_inputfolder != 1 || 
					result_read_execpath != 1 || 
					result_read_ram != 1 || 
					result_read_disk != 1 ||
					result_read_cpu != 1
				){
					fprintf(stderr, "Failed to read the pipe\n");
					return;
				}

				vmtype.id[MAX_STRING_SIZE - 1] = '\0';
				vmtype.input_folder[MAX_PATH_SIZE - 1] = '\0';
				vmtype.exec_path[MAX_PATH_SIZE - 1] = '\0';

				if(datacenter_define_VM(dc, &vmtype) != 0){

					fprintf(stderr, "Failed to define VM.\n");
					char result = 1;
					int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));
					if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}
					break;
				}

				
				char result = 0;
				int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));
					if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

				break;
			}
				
			case RESERVE:{

				Reservation reservation = {0};

				reservation.client_id = (int) client_id; // cast: client_id da sessão é unsigned int, mas o protocolo do LIST envia int

				int result_read_resId = read_all(fd_pipe_pedidos, &reservation.id, sizeof(reservation.id));
				int result_read_itemscount = read_all(fd_pipe_pedidos, &reservation.items_count, sizeof(reservation.items_count));

				if (result_read_resId != 1 || result_read_itemscount != 1){
					fprintf(stderr, "Failed to read the pipe\n");
					return;
				}

				reservation.id[MAX_STRING_SIZE - 1] = '\0';

				if (reservation.items_count > MAX_RESERVATIONS_ITEMS){
					fprintf(stderr, "The maximum amount of items is 32 !\n");
					return;
				}

				if (reservation.items_count == 0){
					fprintf(stderr, "Quantidade de tipos de VM inválida, precisa ser maior que 0 e no máximo até 32 !\n");
					return;
				}

				// LOOP de leitura dos itens

				for (size_t i = 0; i < reservation.items_count; i++){

					int result_read_vmtypeId = read_all(fd_pipe_pedidos, &reservation.items[i].vm_type_id, sizeof(reservation.items[i].vm_type_id));
					int result_read_amount = read_all(fd_pipe_pedidos, &reservation.items[i].amount, sizeof(reservation.items[i].amount));
					int result_read_serverId = read_all(fd_pipe_pedidos, &reservation.items[i].server_id, sizeof(reservation.items[i].server_id));

					if (result_read_vmtypeId != 1 || result_read_amount != 1 || result_read_serverId != 1){
						fprintf(stderr, "Failed to read the pipe\n");
						return;
					}

					reservation.items[i].vm_type_id[MAX_STRING_SIZE - 1] = '\0';
				}

				

				if (contador_reservas > 0){

					fprintf(stderr, "Número máximo de reservas por sessão atingido.\n");

					char result = 1;

					int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

					if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

					break;
					
				}

				if (datacenter_reserve(dc, &reservation) != 0) { // Em caso de erro

					fprintf(stderr, "Failed to reserve VMs.\n");

					char result = 1;

					int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

					if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

					break;	
				}

				contador_reservas++;

				// Em caso de sucesso

				char result = 0;

				int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

				if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

				break;
			}

			case EXE:{
				char reservation_id[MAX_STRING_SIZE];

				int result_read_reservationId = read_all(fd_pipe_pedidos, &reservation_id, sizeof(reservation_id));
				
				reservation_id[MAX_STRING_SIZE - 1] = '\0'; // Põe o byte terminador

				if (result_read_reservationId != 1){
					fprintf(stderr, "Failed to read the reservation Id.\n");
					return;
				}

				if (datacenter_execute(dc, reservation_id) != 0) {

 					fprintf(stderr, "Failed to execute reservation.\n");

 					char result = 1;

					int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

					if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

					break;
				}

				char result = 0;
				
				int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

				if(result_write_all == -1){fprintf(stderr, "Failed to write on the pipe.\n"); return;}

				break;

			}

			case LIST:{

				pthread_mutex_lock(&dc->mutex); // Fazemos o lock, pois a thread vigia pode fechar uma vm a qualquer momento

				// Contagem de vms

				size_t total_hosted_vms = 0;

				for (size_t i = 0; i < dc->num_servers; i++){

					total_hosted_vms = total_hosted_vms + (dc->servers[i].num_hosted_vms);
				}

				// Envio da resposta

				char result = 0;

				int result_write_all = write_all(fd_pipe_respostas,&result, sizeof(result));

				int result_write_numvms = write_all(fd_pipe_respostas, &total_hosted_vms, sizeof(total_hosted_vms));

				if(result_write_all == -1 || result_write_numvms == -1){
					fprintf(stderr, "Failed to write on the pipe.\n"); 
					pthread_mutex_unlock(&dc->mutex);
					return;
				}

				for (size_t i = 0; i < dc->num_servers; i++){
					for (size_t j = 0; j < dc->servers[i].num_hosted_vms; j++){
							VM *atual = dc->servers[i].hosted_vms[j];

							char state_vm = (char) atual->state;

							int result_write_vm_id = write_all(fd_pipe_respostas, atual->id, MAX_VM_ID_STRING);
							int result_write_vm_type_id = write_all(fd_pipe_respostas, atual->type->id, MAX_STRING_SIZE);
							int result_write_clientid = write_all(fd_pipe_respostas, &atual->client_id, sizeof(int));
							int result_write_serverID = write_all(fd_pipe_respostas, &atual->server->id, sizeof(size_t));
							int result_write_vm_state = write_all(fd_pipe_respostas, &state_vm, sizeof(char));

							if (result_write_vm_id == -1 ||
								result_write_vm_type_id == -1||
								result_write_clientid == -1||
								result_write_serverID == -1 ||
								result_write_vm_state == -1){

									fprintf(stderr, "Failed to write on the pipe.\n"); 
									pthread_mutex_unlock(&dc->mutex);
									return;
								}
						}
				}
				pthread_mutex_unlock(&dc->mutex);
				break;
			}

				
			default:
				printf("Comando ainda não implementado\n");
				break;
		}
		
	}
}

static int limpeza_fifo(const char * nome_fifo){

	int try_to_delete_fifo = unlink(nome_fifo); 

	if (try_to_delete_fifo == -1){ // Em caso de erro
		if(errno != ENOENT){ // Apenas tratamos os erros em que não sejam ligados a condição de não haver ainda o FIFO.
			fprintf(stderr, "Erro na exclusão do FIFO %s \n", strerror(errno));
			return 1;
		}
	 }
	return 0;
}

int main(int argc, char **argv){
	DataCenter dc;
	// Alterando argc para que ele verifique se foram recebidos 7 argumentos, pois o vetor tem 8 com ./cloudIST
	if (argc != 8) {
		fprintf(stderr, "Usage: %s <servers> <ram> <disk> <cpus> <local_cores> <max_clients> <register_fifo>\n", argv[0]); 
		return 1;
	}
	
	size_t servers;
	size_t ram;
	size_t disk;	
	double cpu;
	size_t local_cores;
	size_t max_clients;
	const char * nome_do_FIFO_de_registro = argv[7];
	
	
	
	
	// Cada parse devolve 0 se a conversão correu bem e 1 se falhou
	// O parse converte texto em número.
	if (parse_size_t_arg(argv[1], &servers) != 0 ||
	parse_size_t_arg(argv[2], &ram) != 0 ||
	parse_size_t_arg(argv[3], &disk) != 0 ||
	parse_double_arg(argv[4], &cpu) != 0 ||
	parse_size_t_arg(argv[5], &local_cores) != 0 || local_cores == 0 || // 0 cores não faz sentido
	parse_size_t_arg(argv[6], &max_clients) != 0 || max_clients == 0) // 0 cliets, não haverá nenhuma máquina trabalhadora
	{ 
		fprintf(stderr, "Invalid command line arguments.\n");
		return 1;
	}
	
	if (strlen(nome_do_FIFO_de_registro) >= MAX_PIPE_PATH_LENGTH){ // Tamanho máximo do FIFO é de 40 bytes/chars
		fprintf(stderr, "Invalid FIFO max size, must be up to 40 including the terminator byte.\n");
		return 1;
	}
	
	// Tentamos sempre apagar o FIFO em caso de já termos ele criado antes
	int result_limpeza_fifo = limpeza_fifo(nome_do_FIFO_de_registro);
	
	if (result_limpeza_fifo == 1){
		return 1;
	}
	
	int resultado_mkfifo = mkfifo(nome_do_FIFO_de_registro, 0600); // -> 0600 (Permisões) Dono lê e escreve, outros e grupo não podem nem ler nem escrever
	
	if (resultado_mkfifo == -1){
		fprintf(stderr, "Error creating a FIFO. %s\n", strerror(errno));
		return 1;
	}

	datacenter_init(&dc); // Teve que ser movido para cá pelo fato de que há verificações a serem feitas antes dele
	
	dc.local_cores = local_cores;
	
	Resources resources = {
    .ram = ram,
    .disk = disk,
    .cpu = cpu
	};

	if(datacenter_configure(&dc, servers, &resources) != 0){
		fprintf(stderr, "Failed to configure Data Center.\n");
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	int fd_fifo_registo = open(nome_do_FIFO_de_registro, O_RDONLY);

	if (fd_fifo_registo < 0){
		fprintf(stderr, "Failed to open the fifo. %s\n", strerror(errno));
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}
	
	// Leitura do OP_CODE
	char OP_CODE;

	int result_read_OPCODE = read_all(fd_fifo_registo, &OP_CODE, 1); // O terceiro argumento size é 1 por que o OP_CODE tem tamanho 1

	if (result_read_OPCODE != 1){
		fprintf(stderr, "Failed to read the OP_CODE\n");
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	// Variáveis do PIPE

	char pipe_client_pedidos[MAX_PIPE_PATH_LENGTH];
	char pipe_client_respostas[MAX_PIPE_PATH_LENGTH];
	unsigned int client_id;

	if (OP_CODE == CONNECT){ // Connect

	
		int result_read_pipe_pedidos = read_all(fd_fifo_registo, pipe_client_pedidos, sizeof pipe_client_pedidos);
		int result_read_pipe_respostas = read_all(fd_fifo_registo, pipe_client_respostas, sizeof pipe_client_respostas);
		int result_read_client_id = read_all(fd_fifo_registo,&client_id, sizeof client_id);

		if (result_read_pipe_pedidos !=1 || result_read_pipe_respostas != 1 || result_read_client_id != 1){
		fprintf(stderr, "Failed to read the connect request\n");
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
		}

		pipe_client_pedidos[MAX_PIPE_PATH_LENGTH -1] = '\0';
		pipe_client_respostas[MAX_PIPE_PATH_LENGTH -1] = '\0';

		printf("Pipe pedidos: %s\n", pipe_client_pedidos);
		printf("Pipe respostas: %s\n", pipe_client_respostas);
		printf("Client ID: %u\n", client_id);

	}

	else { // Em caso de que não seja um connect
		
		fprintf(stderr, "OP_CODE is different than 1 = CONNECT.\n");
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	// Abertura dos PIPES de pedidos e respostas -> ATENÇÃO NA ORDEM pois o OPEN é bloqueante

	int fd_pipe_pedidos = open(pipe_client_pedidos, O_RDONLY);

	if (fd_pipe_pedidos < 0){
		fprintf(stderr, "Couldn't open the pipe pedidos !\n");
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	int fd_pipe_respostas = open(pipe_client_respostas, O_WRONLY);

	if(fd_pipe_respostas < 0){
		fprintf(stderr, "Couldn't open the pipe respostas !\n");
		close(fd_pipe_pedidos);
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	// Montagem da mensagem resposta

	char buffer_mensagem[1 + (sizeof(size_t) * 3) + sizeof(double)] = {0}; // Total = 1 + 8 + 8 + 8 + 8 = 33 bytes
	int pos_result = 0;
	int pos_numservers = 1;
	size_t pos_ram = sizeof(size_t) + 1;
	size_t pos_disk = (sizeof(size_t) * 2) + 1;
	size_t pos_cpu = (sizeof(size_t) * 3) + 1;

	char result = 0;
	buffer_mensagem[pos_result] = result;

	memcpy(&buffer_mensagem[pos_numservers], &servers, sizeof(servers));
	memcpy(&buffer_mensagem[pos_ram], &ram, sizeof(ram));
	memcpy(&buffer_mensagem[pos_disk], &disk, sizeof(disk));
	memcpy(&buffer_mensagem[pos_cpu], &cpu, sizeof(cpu));
	
	// Envio da mensagem resposta

	int result_write_all = write_all(fd_pipe_respostas,buffer_mensagem, sizeof(buffer_mensagem));

	if (result_write_all == -1){
		fprintf(stderr, "Couldn't write in the pipe respostas !\n");
		close(fd_pipe_pedidos);
		close(fd_pipe_respostas);
		close(fd_fifo_registo);
		limpeza_fifo(nome_do_FIFO_de_registro);
		datacenter_destroy(&dc);
		return 1;
	}

	atender_sessao(&dc,fd_pipe_pedidos,fd_pipe_respostas,client_id);

	// Limpeza pending reservations
	datacenter_pending_reservations_cleanup(&dc, (int) client_id);

	


	// //2. Criando as threads
	// pthread_t threads[max_threads]; // Um array com uma posição por thread exemplo: se max_threads = 2 -> threads[0] threads[1] threads[2]

	// for(size_t k = 0; k < max_threads; k ++){ // A cada volta desse for cria uma thread nova
	// 	if(pthread_create(&threads[k], NULL, worker, &trabalho) != 0){ // Cria uma thread nova e faz com que ela execute a função worker
	// 		fprintf(stderr, "Failed to create thread\n");

	// 		// Nesse momento temos que esperar pelas threads que já foram criadas acabarem de processar os .conf
	// 		for(size_t j = 0; j < k; j ++){
	// 			pthread_join(threads[j], NULL); // Ele vai esperar pelas threads[j]
	// 		}

	// 		// Limpeza abaixo
	// 		pthread_mutex_destroy(&trabalho.mutex_indice); // Destroi o Mutex
	// 		conflist_free(&lista); // Libera a lista de .conf
	// 		datacenter_destroy(&dc); // Destroi o dc
	// 		return 1;
	// 	}
	// }
	// // Depois de todas as threads serem criadas vamos fazer o join delas (Esperar que acabem)
	// for(size_t k = 0; k < max_threads; k++){
	// 	pthread_join(threads[k], NULL);
	// }

	close(fd_fifo_registo);
	close(fd_pipe_pedidos);
	close(fd_pipe_respostas);
	limpeza_fifo(nome_do_FIFO_de_registro);
	datacenter_destroy(&dc);
	return 0;
}

