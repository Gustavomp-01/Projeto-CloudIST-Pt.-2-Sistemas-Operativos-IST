#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>
#include <sys/types.h>
#include <errno.h>

#include "api.h"
#include "parser.h"
#include "filesystem.h"

// Variáveis de estado de sessão
static int fd_pipe_pedidos = -1; // -1 pipe ainda não está aberto
static int fd_pipe_respostas = -1; // -1 pipe ainda não está aberto
static char pipe_client_pedidos[MAX_PIPE_PATH_LENGTH];
static char pipe_client_respostas[MAX_PIPE_PATH_LENGTH];


void pretty_print_cloud_specs(size_t num_servers, size_t ram, size_t disk, double cpus) {
    printf("╔══════════════════════════════════════════╗\n");
    printf("║         CloudIST - Connected!            ║\n");
    printf("╠══════════════════════════════════════════╣\n");
    printf("║                                          ║\n");
    printf("║  Servers       : %-24zu║\n", num_servers);
    printf("║  RAM / Server  : %-24zu║\n", ram);
    printf("║  Disk / Server : %-24zu║\n", disk);
    printf("║  CPUs / Server : %-24.2f║\n", cpus);
    printf("║                                          ║\n");
    printf("╚══════════════════════════════════════════╝\n");
    printf("\n");
}

char *convert_vm_state_to_string(VMState state) {
    switch (state) {
        case VM_STATE_RESERVED:   return "RESERVED";
        case VM_STATE_RUNNING:    return "RUNNING";
        case VM_STATE_TERMINATED: return "TERMINATED";
        default:                  return "UNKNOWN";
    }
}

void print_vm(char * vm_id, char * vm_type_id, size_t server_id, char vm_state) {
    printf("VM ID : %s | VM Type: %s | Server ID: %zu | State: %s\n",
                vm_id,
                vm_type_id,
                server_id,
                convert_vm_state_to_string((VMState) vm_state));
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

int cloudIst_connect(char const* req_pipe_path, char const* resp_pipe_path, char const* server_pipe_path, unsigned int client_id) {
    

    snprintf(pipe_client_pedidos, sizeof(pipe_client_pedidos), "%s", req_pipe_path); // Passando o valor de req_pipe_path para pipe_client_pedidos
    snprintf(pipe_client_respostas,sizeof(pipe_client_respostas), "%s", resp_pipe_path);// Passando o valor de resp_pipe_path para pipe_client_respostas

    // Chamadas de limpeza do FIFO antes de mk FIFO
    if(limpeza_fifo(pipe_client_pedidos) != 0 || limpeza_fifo(pipe_client_respostas) != 0){
        return 1;
    }

    int resultado_mkfifo_pedidos = mkfifo(pipe_client_pedidos, 0600);

    if (resultado_mkfifo_pedidos == -1){
		fprintf(stderr, "Error creating a FIFO. %s\n", strerror(errno));
		return 1;
	}

    int resultado_mkfifo_respostas = mkfifo(pipe_client_respostas, 0600);

    if (resultado_mkfifo_respostas == -1){
		fprintf(stderr, "Error creating a FIFO. %s\n", strerror(errno));
        limpeza_fifo(pipe_client_pedidos);
		return 1;
	}

    int fd_fifo_registo = open(server_pipe_path, O_WRONLY);

    if (fd_fifo_registo < 0){
		fprintf(stderr, "Failed to open the fifo. %s\n", strerror(errno));
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
		return 1;
	}

    // Montagem da mensagem de CONNECT

    // 1 Opcode 40 cada pipe e 4 unsigned int -> {0} põe os 89 bytes a 0
    char buffer_mensagem[1+ MAX_PIPE_PATH_LENGTH+ MAX_PIPE_PATH_LENGTH + sizeof(unsigned int) + sizeof(pid_t)] = {0}; // Tamanho da mensagem = 89
    int pos_OPCODE = 0;
    int pos_pipe_pedidos = 1;
    int pos_pipe_respostas = MAX_PIPE_PATH_LENGTH + 1;
    int pos_clientID = (MAX_PIPE_PATH_LENGTH * 2) + 1;
    int pos_pid = (MAX_PIPE_PATH_LENGTH * 2) + 5;
    buffer_mensagem[pos_OPCODE] = CONNECT;
    pid_t pid_client = getpid();

    memcpy(&buffer_mensagem[pos_pipe_pedidos], pipe_client_pedidos, MAX_PIPE_PATH_LENGTH);  

    memcpy(&buffer_mensagem[pos_pipe_respostas], pipe_client_respostas, MAX_PIPE_PATH_LENGTH);

    memcpy(&buffer_mensagem[pos_clientID], &client_id, sizeof(unsigned int));

    memcpy(&buffer_mensagem[pos_pid],&pid_client, sizeof(pid_t));

    // Envio da mensagem CONNECT

    int result_write_all = write_all(fd_fifo_registo, buffer_mensagem, sizeof(buffer_mensagem));

    if (result_write_all == -1){
        fprintf(stderr, "Failed to write the message\n");
        close(fd_fifo_registo);
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
        return 1;
    }

    // Após a mensagem ser enviada podemos fechar o fifo registo
    close(fd_fifo_registo);

    // Abertura dos PIPES de pedidos e respostas -> ATENÇÃO NA ORDEM pois o OPEN é bloqueante

    fd_pipe_pedidos = open(pipe_client_pedidos, O_WRONLY);

    if (fd_pipe_pedidos < 0){
		fprintf(stderr, "Failed to open the fifo. %s\n", strerror(errno));
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
		return 1;
	}

    fd_pipe_respostas = open(pipe_client_respostas, O_RDONLY);

    if (fd_pipe_respostas < 0){
		fprintf(stderr, "Failed to open the fifo. %s\n", strerror(errno));
        close(fd_pipe_pedidos);
        fd_pipe_pedidos = -1;
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
		return 1;
	}

    // Leitura da resposta do servidor

    size_t num_servers = 0, ram = 0, disk = 0;
    double cpus = 0.0;
    char result;

    int result_read_result = read_all(fd_pipe_respostas, &result, sizeof(result));
    int result_read_numservers = read_all(fd_pipe_respostas, &num_servers, sizeof(num_servers));
    int result_read_ram = read_all(fd_pipe_respostas, &ram, sizeof(ram));
    int result_read_disk = read_all(fd_pipe_respostas, &disk, sizeof(disk));
    int result_read_cpus = read_all(fd_pipe_respostas, &cpus, sizeof(cpus));

    if(result_read_result != 1 || result_read_numservers != 1 || result_read_ram != 1 || result_read_disk != 1 || result_read_cpus != 1){
        fprintf(stderr, "Failed to read the connect response.\n");
        close(fd_pipe_pedidos);
        close(fd_pipe_respostas);
        fd_pipe_pedidos = -1;
        fd_pipe_respostas = -1;
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
        return 1;
    }

    if (result != 0){ // A resposta deve conter result como 0, se não houve algum erro no connect
        fprintf(stderr, "Response invalid from the server !\n");
        close(fd_pipe_pedidos);
        close(fd_pipe_respostas);
        fd_pipe_pedidos = -1;
        fd_pipe_respostas = -1;
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
        return 1;
    }

    //Print server's specifications to stdout
    pretty_print_cloud_specs(num_servers, ram, disk, cpus);
    return 0;
}


int cloudIst_disconnect(void){
    
    char OP_CODE = DISCONNECT;

    int result_write_all = write_all(fd_pipe_pedidos, &OP_CODE, sizeof(OP_CODE));

    if (result_write_all == -1){
        fprintf(stderr, "Couldn't write in the pipe pedidos!\n");
        close(fd_pipe_pedidos);
        close(fd_pipe_respostas);
        fd_pipe_pedidos = -1;
        fd_pipe_respostas = -1;
        limpeza_fifo(pipe_client_pedidos);
        limpeza_fifo(pipe_client_respostas);
        return 1;
    }

    close(fd_pipe_pedidos);
    close(fd_pipe_respostas);
    fd_pipe_pedidos = -1;
    fd_pipe_respostas = -1;
    limpeza_fifo(pipe_client_pedidos);
    limpeza_fifo(pipe_client_respostas);
    return 0;

}

int cloudIst_define(VMType vm_type) {
    
    // Montagem da mensagem

    // Total do buffer = 2.113 bytes
    char buffer_mensagem[1 + MAX_STRING_SIZE + MAX_PATH_SIZE + MAX_PATH_SIZE + sizeof(size_t) + sizeof(size_t) + sizeof(double)] = {0};
    int pos_OPCODE = 0;
    int pos_IdVm = 1;
    int pos_InputFolder = 41;
    size_t pos_execpath = 1065;
    size_t pos_ram = 2089;
    size_t pos_disk = 2097;
    size_t pos_cpu = 2105;

    buffer_mensagem[pos_OPCODE] = DEFINE;

    memcpy(&buffer_mensagem[pos_IdVm], vm_type.id, MAX_STRING_SIZE);
    memcpy(&buffer_mensagem[pos_InputFolder], vm_type.input_folder, MAX_PATH_SIZE);
    memcpy(&buffer_mensagem[pos_execpath], vm_type.exec_path, MAX_PATH_SIZE);
    memcpy(&buffer_mensagem[pos_ram], &vm_type.required.ram, sizeof(size_t));
    memcpy(&buffer_mensagem[pos_disk], &vm_type.required.disk, sizeof(size_t));
    memcpy(&buffer_mensagem[pos_cpu], &vm_type.required.cpu, sizeof(double));

    // Envio da mensagem
    int result_write_all = write_all(fd_pipe_pedidos, buffer_mensagem, sizeof(buffer_mensagem));

    if (result_write_all == -1){
        fprintf(stderr, "Unable to write on the pipe !\n");
        return 1;
    }

    // Leitura da resposta

    char result;

    int result_read_result = read_all(fd_pipe_respostas, &result, sizeof(result));

    if(result_read_result <= 0){
        fprintf(stderr, "Unable to read from the pipe !\n");
        return 1;
    }

    if (result != 0){
        fprintf(stderr, "Unexpected answer from the server !\n");
        return 1;
    }
    return 0;
}

int cloudIst_reserve(Reservation reservation) {
    
    // Montagem e envio da mensagem

    char OP_CODE = RESERVE;

    int result_write_OPCODE = write_all(fd_pipe_pedidos, &OP_CODE,sizeof(OP_CODE));
    int result_write_resID = write_all(fd_pipe_pedidos, &reservation.id, sizeof(reservation.id));
    int result_write_timeout = write_all(fd_pipe_pedidos,&reservation.timeout, sizeof(reservation.timeout));
    int result_write_itemcount = write_all(fd_pipe_pedidos,&reservation.items_count, sizeof(reservation.items_count));

    if (result_write_OPCODE == -1 || result_write_resID == -1 || result_write_itemcount == -1 || result_write_timeout == -1 ){
        fprintf(stderr, "Unable to write on the pipe !\n");
        return 1;
    }

    // LOOP para cada vm
    for (size_t i = 0; i < reservation.items_count; i++){

        int result_write_vmtypeID = write_all(fd_pipe_pedidos, &reservation.items[i].vm_type_id, sizeof(reservation.items[i].vm_type_id));
        int result_write_amount = write_all(fd_pipe_pedidos, &reservation.items[i].amount, sizeof(reservation.items[i].amount));
        int result_write_serverId = write_all(fd_pipe_pedidos, &reservation.items[i].server_id, sizeof(reservation.items[i].server_id));

        if (result_write_vmtypeID == -1 || result_write_amount == -1 || result_write_serverId == -1){
            fprintf(stderr, "Unable to write on the pipe !\n");
            return 1;
        }
    }
    
    // Leitura da resposta

    char result;

    int result_read_result = read_all(fd_pipe_respostas, &result, sizeof(result));

    if(result_read_result <= 0){
        fprintf(stderr, "Unable to read from the pipe !\n");
        return 1;
    }

    if (result != 0){
        fprintf(stderr, "Unexpected answer from the server !\n");
        return 1;
    }
    return 0;
    
}

int cloudIst_run(char *reservation_id) {
    
    // Montagem e envio da mensagem

    char OP_CODE = EXE;

    int result_write_OPCODE = write_all(fd_pipe_pedidos, &OP_CODE, sizeof(OP_CODE));
    int result_write_resId = write_all(fd_pipe_pedidos, reservation_id, MAX_STRING_SIZE);

    if (result_write_OPCODE == -1 || result_write_resId == -1){
            fprintf(stderr, "Unable to write on the pipe !\n");
            return 1;
    }

    // Leitura da resposta

    char result;

    int result_read_result = read_all(fd_pipe_respostas, &result, sizeof(result));

    if(result_read_result <= 0){
        fprintf(stderr, "Unable to read from the pipe !\n");
        return 1;
    }

    if (result != 0){
        fprintf(stderr, "Unexpected answer from the server !\n");
        return 1;
    }
    return 0;

}

int cloudIst_list_vms() {
    
    // Mota o envio da mensagem
    char OP_CODE = LIST;

    int result_write_OPCODE = write_all(fd_pipe_pedidos, &OP_CODE, sizeof(OP_CODE));

    if (result_write_OPCODE == -1){
            fprintf(stderr, "Unable to write on the pipe !\n");
            return 1;
    }

    //Leitura da resposta

    char result;

    int result_read_result = read_all(fd_pipe_respostas, &result, sizeof(result));

    if(result_read_result <= 0){
        fprintf(stderr, "Unable to read from the pipe !\n");
        return 1;
    }

    if (result != 0){
        fprintf(stderr, "Unexpected answer from the server !\n");
        return 1;
    }

    size_t num_vms;

    int result_read_numvms = read_all(fd_pipe_respostas, &num_vms, sizeof(num_vms));

    if (result_read_numvms <= 0){
        fprintf(stderr, "Unable to read from the pipe !\n");
        return 1;
    }

    char vm_id[MAX_VM_ID_STRING] = {0};
    char vmtype_id[MAX_STRING_SIZE] = {0};
    int client_id = 0;
    size_t server_id = 0;
    char vm_state = 0;

    for (size_t i = 0; i < num_vms; i++){

        int result_read_vm_Id = read_all(fd_pipe_respostas, vm_id, MAX_VM_ID_STRING);
        int result_read_vmtype_id = read_all(fd_pipe_respostas, vmtype_id, MAX_STRING_SIZE);
        int result_read_clientId = read_all(fd_pipe_respostas, &client_id, sizeof(int));
        int result_read_serverId = read_all(fd_pipe_respostas, &server_id, sizeof(size_t));
        int result_read_vmstate = read_all(fd_pipe_respostas, &vm_state, sizeof(vm_state));

        if (result_read_vm_Id <= 0 || 
            result_read_vmtype_id <= 0 || 
            result_read_clientId <= 0 ||
            result_read_serverId <= 0 ||
            result_read_vmstate <= 0){

                fprintf(stderr, "Unable to read from the pipe !\n");
                return 1;
            }

            vm_id[MAX_VM_ID_STRING - 1] = '\0';
            vmtype_id[MAX_STRING_SIZE -1] = '\0';

            (void)client_id; // ClientId é lido para o pipe não ficar desalinhado e não é usado no print, por isso o void

            print_vm(vm_id, vmtype_id, server_id, vm_state);

    }
    return 0;
}


int send_command(ParsedCommand *cmd) {

    switch (cmd->type) {
        case CMD_DEFINE:
            if (cloudIst_define(cmd->data.vmtype)) {
                fprintf(stderr, "Error defining VM type %s\n", cmd->data.vmtype.id);
            } else {
                fprintf(stdout, "Defined VM %s\n", cmd->data.vmtype.id);
            }
            break;

        case CMD_RESERVE:
            if (cloudIst_reserve(cmd->data.reservation)) {
                fprintf(stderr, "Error making reservation %s\n", cmd->data.reservation.id);
            } else {
                fprintf(stdout, "Reserved %s\n", cmd->data.reservation.id);
            }
            break;

        case CMD_EXECUTE:
            if (cloudIst_run(cmd->data.id)) {
                fprintf(stderr, "Failed to execute reservation %s.\n", cmd->data.id);
            } else {
                printf("Running reservation %s\n", cmd->data.id);
            }
            break;

        case CMD_LIST:
            if (cloudIst_list_vms()) {
                fprintf(stderr, "Failed to list VMs.\n");
            }
            break;

        case CMD_WAIT:
            if (cmd->data.delay > 0) {
                printf("Waiting...\n");
                struct timespec delay = {
                    .tv_sec = (time_t)(cmd->data.delay / 1000U),
                    .tv_nsec = (long)(cmd->data.delay % 1000U) * 1000000L
                };
                nanosleep(&delay, NULL);
            }
            break;
            
        case CMD_EMPTY:
            break;

        case CMD_HELP: 
            break;

        case CMD_INVALID:
            return 1;

        case EOC:
            return 1;

    }

    return 0;
}