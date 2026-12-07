#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>

#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "filesystem.h"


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

int main(int argc, char **argv){
	DataCenter dc;
	datacenter_init(&dc);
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

	dc.local_cores = local_cores;

	Resources resources = {
    .ram = ram,
    .disk = disk,
    .cpu = cpu
	};

	if(datacenter_configure(&dc, servers, &resources) != 0){
		fprintf(stderr, "Failed to configure Data Center.\n");
		datacenter_destroy(&dc);
		return 1;
	}

	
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

	
	datacenter_destroy(&dc);
	return 0;

}

