#include <sys/time.h>  // For gettimeofday() function
#include <stdio.h>     // For printf, snprintf functions
#include <unistd.h>    // For getpid(), sleep() functions
#include <string.h>    // For string manipulation functions
#include <stdlib.h>    // For srand(), rand() functions

// Design the messaging components
#include <sys/msg.h>    // For message queue functions
#include <sys/ipc.h>    // For IPC functions
#include <sys/types.h>  // For system types

// Design and implement the control and launch of the various processes in the system.
#include <sys/wait.h>  // For wait() and waitpid() functions
#include <signal.h>    // For signal handling

#define MSG_SIZE 256
#define MENU_TYPE 1           // Waiter → Customer
#define ORDER_TYPE 2          // Customer → Chef
#define ORDER_COMPLETE_TYPE 3 // Chef → Waiter

// Design the messaging components
// Message structure for the message queue
struct order { // struct can group related data of different types under a single name -> a single, organized way to easily access all those related variables
    long type;
    char content[MSG_SIZE]; // Message content
};
//

// Design and implement the control and launch of the various processes in the system.
// Global variables for process management
int msgid = -1;
int num_customers = 0;
int num_chefs = 0;
int num_orders_per_customer = 0;
pid_t* customer_pids = NULL;
pid_t* chef_pids = NULL;
pid_t waiter_pid = -1;
volatile int cleanup_done = 0; // Flag to prevent double cleanup
//

void time_function(char* timestamp, size_t size);
void main_loging_function(const char* process_type, int pid, const char* action, const char* details);

void customer_waiting_function(int customer_pid);
void customer_order_function(int customer_pid, const char* order_content);
void customer_eating_function(int customer_pid, int delay_seconds);

void chef_order_from_customer(int chef_pid, const char* order_content);
void chef_completed_order(int chef_pid, const char* order_content);
void chef_cooking(int chef_pid, int delay_seconds);

void waiter_delivered_menu(int waiter_pid);
void waiter_delivered_order(int waiter_pid, const char* order_content);
void waiter_now_delivering(int waiter_pid, int delay_seconds);

void order_content_function(char* order, int customer_pid);
int delay_function(int min_seconds, int max_seconds);

void customer_simulation_function(int customer_id, int num_orders);
void chef_simulation_function(int chef_id);
void waiter_simulation_function(void);

// Design the messaging components
// Message queue management function prototypes
int create_message_queue(void);
int send_menu_message(int msgid, const char* content);
int send_order_message(int msgid, const char* content);
int send_completed_order_message(int msgid, const char* content);
int receive_menu_message(int msgid, struct order* msg);
int receive_order_message(int msgid, struct order* msg);
int receive_completed_order_message(int msgid, struct order* msg);
void cleanup_message_queue(int msgid);
//

// Process function prototypes
void customer_process(int customer_id, int num_orders, int msgid);
void chef_process(int chef_id, int msgid);
void waiter_process(int msgid);
void cleanup_all_processes(void);
void signal_handler(int sig);
//

int main(int argc, char* argv[]) {
  // Set up signal handling
  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);
  
  // Parse command line arguments
  if (argc != 4) {
      printf("Usage: %s <num_customers> <num_chefs> <num_orders_per_customer>\n", argv[0]);
      printf("Example: %s 3 2 5\n", argv[0]);
      return 1;
  }
  
  num_customers = atoi(argv[1]);
  num_chefs = atoi(argv[2]);
  num_orders_per_customer = atoi(argv[3]);
  
  // Validate input
  if (num_customers <= 0 || num_chefs <= 0 || num_orders_per_customer <= 0) {
      printf("Error: All parameters must be positive integers\n");
      return 1;
  }
  
  // Set random seed using TUID
  // TODO: Replace with your actual TUID number
  // TUID is typically a 9-digit number (e.g., 915123456)
  unsigned int tuid = 916058870; // CHANGE THIS to your actual TUID
  srand(tuid);
  
  // Print log header as required: TUID # of Orders # Customers # Chefs
  printf("%u %d %d %d\n", tuid, num_orders_per_customer, num_customers, num_chefs);
  
  printf("Restaurant Management System - Process Control Demo\n");
  printf("==================================================\n");
  printf("Customers: %d, Chefs: %d, Orders per customer: %d\n\n", 
          num_customers, num_chefs, num_orders_per_customer);
  
  // Create message queue
  msgid = create_message_queue();
  if (msgid == -1) {
      printf("Error: Failed to create message queue\n");
      return 1;
  }
  printf("Message queue created successfully (ID: %d)\n\n", msgid);
  
  // Allocate memory for process IDs
  customer_pids = malloc(num_customers * sizeof(pid_t));
  chef_pids = malloc(num_chefs * sizeof(pid_t));

  if (!customer_pids || !chef_pids) {
      printf("Error: Memory allocation failed\n");
      cleanup_message_queue(msgid);
      return 1;
  }
  
  // Create waiter process
  waiter_pid = fork();
  if (waiter_pid == 0) {
      // Child process - waiter
      waiter_process(msgid);
      exit(0);
  } else if (waiter_pid == -1) {
      printf("Error: Failed to create waiter process\n");
      cleanup_all_processes();
      return 1;
  }
  
  printf("Waiter process created (PID: %d)\n\n", waiter_pid);
  
  // Create chef processes
  for (int i = 0; i < num_chefs; i++) {
      chef_pids[i] = fork();
      if (chef_pids[i] == 0) {
          // Child process - chef
          chef_process(i + 1, msgid);
          exit(0);
      } else if (chef_pids[i] == -1) {
          printf("Error: Failed to create chef process %d\n", i + 1);
          cleanup_all_processes();
          return 1;
      }
      printf("Chef process %d created (PID: %d)\n", i + 1, chef_pids[i]);
  }

  printf("\n");

  // Create multiplecustomer processes
  for (int i = 0; i < num_customers; i++) { // i + 1 = customer ID
      customer_pids[i] = fork(); // Create a new process
      if (customer_pids[i] == 0) {
          // Child process - customer
          customer_process(i + 1, num_orders_per_customer, msgid); // Each process runs independently
          exit(0);
      } else if (customer_pids[i] == -1) { // Handle fork() failure
          printf("Error: Failed to create customer process %d\n", i + 1); 
          cleanup_all_processes();
          return 1;
      }
      printf("Customer process %d created (PID: %d)\n", i + 1, customer_pids[i]);
  }
  
  printf("\nAll processes created successfully!\n");
  printf("Press Ctrl+C to terminate all processes\n");
  printf("==================================================\n\n");
  

  // Proccess Management
  // Wait for all customer processes to complete
  printf("Waiting for all customer processes to complete...\n\n");
  for (int i = 0; i < num_customers; i++) {
      int status;
      waitpid(customer_pids[i], &status, 0);
      printf("Customer process %d completed\n", i + 1);
  }
  
  printf("\n==================================================\n");
  printf("All customer processes completed. Terminating remaining processes...\n\n");
  
  // Terminate chef processes
  printf("Terminating chef processes...\n");
  for (int i = 0; i < num_chefs; i++) {
      printf("Terminating chef process %d...\n", i + 1);
      kill(chef_pids[i], SIGTERM);
  }

  // Terminate waiter processes
  printf("Terminating waiter process...\n");
  kill(waiter_pid, SIGTERM);
  
  // Wait for all processes to terminate
  printf("Waiting for all processes to terminate...\n");
  for (int i = 0; i < num_chefs; i++) {
      waitpid(chef_pids[i], NULL, 0);
      printf("Chef process %d terminated\n", i + 1);
  }
  waitpid(waiter_pid, NULL, 0);
  printf("Waiter process terminated\n");
  
  // Cleanup
  printf("Cleaning up resources...\n");
  cleanup_all_processes();
  printf("All processes terminated and cleaned up\n");
  
  return 0;
}

// Time Function
void time_function(char* timestamp, size_t size){
  struct timeval tv; // Creates a structure to hold time information
  gettimeofday(&tv, NULL); // Get current time and stores it in tv
  // &tv: Address of the timeval structure
  // NULL: Timezone parameter (I dont need it)

  // snprintf(): Safely formats timestam string
  snprintf(timestamp, size, "%ld.%06d", tv.tv_sec, (int)tv.tv_usec);
  // tv.tv_sec: Seconds since January 1, 1970
  // tv.tv_usec: Microseconds (0 to 999,999)
  // "%ld.%06ld": 6 digit ling with leading zeros : example 123456789.123456
}

// Main Logging Function
void main_loging_function(const char* process_type, int pid, const char* action, const char* details){
  char timestamp[32];
  time_function(timestamp, sizeof(timestamp)); 

  printf("[%s] %s %d %s: %s\n\n", timestamp, process_type, pid, action, details);
}

/*
   A: Customer Logging Functions
*/

// Specific Logging Function 01: Logs when a customer is waiting for menu from a waiter
// At the begining of each customer cycle and before the customer can place order
void customer_waiting_function(int customer_pid){
  main_loging_function("CUSTOMER", customer_pid, "waiting", "for menu");
}

// Specific Logging Function 02: Logs whem customer places an order
// After the customer decides what to order
// Before sending the order to the message queue
void customer_order_function(int customer_pid, const char* order_content){
  char details[512]; // Create buffer for formatted message
  snprintf(details, sizeof(details), "placed an order: '%s'", order_content);
  main_loging_function("CUSTOMER", customer_pid, "placed", details);
}

// Specific Logging Function 03: Logs when a customer is eating their food
// After the customer recieves their food
// During the eating simulation period
void customer_eating_function(int customer_pid, int delay_seconds){
  char details[256];
  snprintf(details, sizeof(details), "eating (will finish in %d seconds)", delay_seconds);
  main_loging_function("CUSTOMER", customer_pid, "eating", details);
}

/*
   B: Chef Logging Functions
*/

// Specific Logging Function 01: Logs when a chef recieve an order from the message queue
// When a chef retrieves an order from the message queue
// At the start of food preparation
void chef_order_from_customer(int chef_pid, const char* order_content){
  char details[512];
  snprintf(details, sizeof(details), "received: '%s'", order_content);
  main_loging_function("CHEF", chef_pid, "received", details);
}

// Specific Logging Function 02: Logs when a chef finishes preparing an order
// After the chef finishes cooking
// Before sending the completed order back to the message queue
void chef_completed_order(int chef_pid, const char* order_content){
  char details[512];
  snprintf(details, sizeof(details), "completed: '%s'", order_content);
  main_loging_function("CHEF", chef_pid, "completed", details);
} 

// Specific Logging Function 03: Logs when a chef finishes 
// During the cooking simulation period
// After receiving an order, before completing it
void chef_cooking(int chef_pid, int delay_seconds){
  char details[256];
  snprintf(details, sizeof(details), "cooking (will finish in %d seconds)", delay_seconds);
  main_loging_function("CHEF", chef_pid, "cooking", details);
}

/*
   C: Waiter Logging Functions
*/

// Specific Logging Function 01: Logs when a waiter delivers a menue to a customer
// When a waiter send a menu message to the message queue
// At the beginning of each customer cycle 
void waiter_delivered_menu(int waiter_pid){
  main_loging_function("WAITER", waiter_pid, "delivered", "menu to customer");
}

// Specific Logging Function 02: Logs when a waiter delivers a completed order to a customer
// After the waiter recieves a completed order from the message queue
// When the waiter delivers the food to the customer
void waiter_delivered_order(int waiter_pid, const char* order_content){
  char details[512];
  snprintf(details, sizeof(details), "delivered: '%s'", order_content);
  main_loging_function("WAITER", waiter_pid, "delivered", details);
}

// Specific Logging Function 03: Logs when a waiter in the process of delivering an order
// During the delivery simulation period
// After recieving a completed order, before delivering it
void waiter_now_delivering(int waiter_pid, int delay_seconds){
  char details[256];
  snprintf(details, sizeof(details), "delivering order (will finish in %d seconds)", delay_seconds);
  main_loging_function("WAITER", waiter_pid, "delivering", details);
}

// Utility Function 1
void order_content_function(char* order, int customer_pid){
  // Formats the order message string
  snprintf(order, MSG_SIZE, "Order from Customer %d", customer_pid);
}

// Utility Function 2
int delay_function(int min_seconds, int max_seconds){
  // Generate randome number between min and max seconds
  return min_seconds + (rand() % (max_seconds - min_seconds + 1));
}

// Process Simulation Function: Customer
void customer_simulation_function(int customer_id, int num_orders){
    pid_t customer_pid = getpid(); //  Gets the actual process ID
    char order_content[MSG_SIZE]; // Buffer for order message
    
    printf("=== Customer Process %d (PID: %d) started ===\n", customer_id, customer_pid);
    
    // Loop for each order
    for (int order_num = 1; order_num <= num_orders; order_num++) {
        // Wait for menu
        customer_waiting_function(customer_pid);
        sleep(1); //  1-second delay (simulating waiting)
        
        // Create and place order
        order_content_function(order_content, customer_pid);
        customer_order_function(customer_pid, order_content);
        
        // Simulate deciding on order
        sleep(1); //  1-second delay (simulating waiting)
        
        // Simulate eating
        int eating_time = delay_function(2, 6); //Random delay between 2-6 seconds
        customer_eating_function(customer_pid, eating_time); // Logs eating activity
        sleep(eating_time);
        
        printf("Customer %d completed order %d\n", customer_id, order_num);
    }
    
    printf("=== Customer Process %d finished ===\n", customer_id);
}


// Process Simulation Function: Chef
void chef_simulation_function(int chef_id) {
    pid_t chef_pid = getpid();
    char order_content[MSG_SIZE];
    
    printf("=== Chef Process %d (PID: %d) started ===\n", chef_id, chef_pid);
    
    while (1) { // Infinite loop for continuous work
        // Simulate receiving order
        snprintf(order_content, MSG_SIZE, "Order from Customer %d", rand() % 1000);
        chef_order_from_customer(chef_pid, order_content);
        
        // Simulate cooking (random delay 1-5 seconds)
        int cooking_time = delay_function(1, 5);
        chef_cooking(chef_pid, cooking_time);
        sleep(cooking_time);
        
        // Complete the order
        chef_completed_order(chef_pid, order_content);
        
        // Brief pause before next order
        sleep(delay_function(1, 2));
    }
}

// Process Simulation Function: Waiter
void waiter_simulation_function(void) {
    pid_t waiter_pid = getpid();
    char order_content[MSG_SIZE];
    
    printf("=== Waiter Process (PID: %d) started ===\n", waiter_pid);
    
    // Initial menu delivery
    waiter_delivered_menu(waiter_pid);
    
    while (1) { // Infinite loop for continuous work
        // Simulate receiving completed order
        snprintf(order_content, MSG_SIZE, "Order from Customer %d", rand() % 1000);
        
        // Simulate delivering order (2 seconds)
        waiter_now_delivering(waiter_pid, 2);
        sleep(2);
        
        // Deliver the order
        waiter_delivered_order(waiter_pid, order_content);
        
        // Deliver menu to next customer
        waiter_delivered_menu(waiter_pid);
        
        // Brief pause
        sleep(1);
    }
}

/*
   D: Message Queue Management Functions
*/

// Create message queue
int create_message_queue(void){
  key_t key = ftok(".", 'R'); // ftok() generate key from current directory
  int msgid = msgget(key, IPC_CREAT | 0666); // msgget() creates a new message queue or returns an ID
  if (msgid == -1) {
      perror("msgget");
  }
  return msgid;
}

// Send menu message
int send_menu_message(int msgid, const char* content) {
  struct order msg;
  msg.type = MENU_TYPE;
  strncpy(msg.content, content, MSG_SIZE - 1);
  msg.content[MSG_SIZE - 1] = '\0';
  int result = msgsnd(msgid, &msg, sizeof(msg.content), 0);
  if (result == -1) {
      perror("msgsnd");
  }
  return result;
}

// Send order message
int send_order_message(int msgid, const char* content) {
  struct order msg;
  msg.type = ORDER_TYPE; // Set message type
  strncpy(msg.content, content, MSG_SIZE - 1); //Set message content
  msg.content[MSG_SIZE - 1] = '\0'; // Sendto queue
  int result = msgsnd(msgid, &msg, sizeof(msg.content), 0);
  if (result == -1) {
      perror("msgsnd");
  }
  return result;
}

// Send completed order message
int send_completed_order_message(int msgid, const char* content) {
  struct order msg;
  msg.type = ORDER_COMPLETE_TYPE;
  strncpy(msg.content, content, MSG_SIZE - 1);
  msg.content[MSG_SIZE - 1] = '\0';
  int result = msgsnd(msgid, &msg, sizeof(msg.content), 0);
  if (result == -1) {
      perror("msgsnd");
  }
  return result;
}

// Receive menu message
int receive_menu_message(int msgid, struct order* msg) {
  int result = msgrcv(msgid, msg, sizeof(msg->content), MENU_TYPE, 0);
  if (result == -1) {
      perror("msgrcv");
  }
  return result;
}

// Receive order message
int receive_order_message(int msgid, struct order* msg) {
  int result = msgrcv(msgid, msg, sizeof(msg->content), ORDER_TYPE, 0);
  if (result == -1) {
      perror("msgrcv");
  }
  return result;
}

// Receive completed order message
int receive_completed_order_message(int msgid, struct order* msg) {
  int result = msgrcv(msgid, msg, sizeof(msg->content), ORDER_COMPLETE_TYPE, 0); // Only receive messages with type ORDER_COMPLETE_TYPE
  if (result == -1) {
      perror("msgrcv");
  }
  return result;
}

// Cleanup message queue
void cleanup_message_queue(int msgid) { // Cleanup prevents resource leaks.
  if (msgctl(msgid, IPC_RMID, NULL) == -1) {
      perror("msgctl");
  }
}

/*
  Design and implement the control and launch of the various processes in the system.
*/

// Signal handler for cleanup
void signal_handler(int sig) {
  printf("\nReceived signal %d. Cleaning up...\n", sig);
  cleanup_all_processes();
  exit(0);
}

// Cleanup all processes and resources
void cleanup_all_processes(void) {
  // Prevent double cleanup (e.g., from signal handler and normal shutdown)
  if (cleanup_done) {
    return;
  }
  cleanup_done = 1;
  
  printf("Starting cleanup process...\n");

  // Terminate all processes
  if (waiter_pid > 0) {
    printf("Terminating waiter process (PID: %d)...\n", waiter_pid);
    kill(waiter_pid, SIGTERM);
  }
  
  for (int i = 0; i < num_chefs; i++) {
    if (chef_pids && chef_pids[i] > 0) {
      printf("Terminating chef process %d (PID: %d)...\n", i + 1, chef_pids[i]);
      kill(chef_pids[i], SIGTERM);
    }
  }
  
  for (int i = 0; i < num_customers; i++) {
    if (customer_pids && customer_pids[i] > 0) {
      printf("Terminating customer process %d (PID: %d)...\n", i + 1, customer_pids[i]);
      kill(customer_pids[i], SIGTERM);
    }
  }
  
  // Cleanup message queue
  if (msgid != -1) {
    printf("Cleaning up message queue (ID: %d)...\n", msgid);
    cleanup_message_queue(msgid);
  }
  
  // Free memory
  if (customer_pids) {
    free(customer_pids);
    customer_pids = NULL;
    printf("Freed customer process memory\n");
  }
  if (chef_pids) {
    free(chef_pids);
    chef_pids = NULL;
    printf("Freed chef process memory\n");
  }

  printf("Cleanup completed\n");
}


/*
   : Customer process implementation

    1.Wait for menu (blocking receive from message queue)
    2.Log menu reception (using existing logging functions)
    3.1-second delay (deciding on order)
    4.Create order content (with customer PID)
    5.Send order (to message queue)
    6.Log order placement (using existing logging functions)
    7.2-6 second delay (eating simulation)
    8.Log eating activity (using existing logging functions)
    9.Loop back (for next order)
*/

// Each customer porocess runs this loop independently
void customer_process(int customer_id, int num_orders, int msgid) { //msgid: message queue ID
  pid_t customer_pid = getpid(); // get actual pricess ID
  char order_content[MSG_SIZE]; // buffer for order text (temporary storage area)
  struct order msg; // message striucture for recieving 
  
  printf("\n=== Customer Process %d (PID: %d) started ===\n\n", customer_id, customer_pid);
  
  for (int order_num = 1; order_num <= num_orders; order_num++) {
    // Wait for menu
    customer_waiting_function(customer_pid);
    if (receive_menu_message(msgid, &msg) == -1) { // error handling
      printf("Customer %d: Failed to receive menu\n", customer_id);
      break;
    }
    printf("Customer %d: Received menu\n\n", customer_id);

    // 1-second delay for deciding on order
    printf("Customer %d: Deciding on order...\n", customer_id);
    sleep(1);
    
    // Create and place order
    order_content_function(order_content, customer_pid); // Format order string
    customer_order_function(customer_pid, order_content); // Logs order placement
    
    if (send_order_message(msgid, order_content) == -1) { // error handling
      printf("Customer %d: Failed to send order\n", customer_id);
      break;
    }
    printf("Customer %d: Order sent\n\n", customer_id);
    
    
    // Simulate eating
    int eating_time = delay_function(2, 6); // Random delay
    customer_eating_function(customer_pid, eating_time); // Logs eating activity
    sleep(eating_time); // Simulate eating
    
    printf("\n--- Customer %d completed order %d ---\n\n", customer_id, order_num);
  }
  
  printf("=== Customer Process %d finished ===\n", customer_id);
}

/*
   : Chef process implementation

    1.Receive order from message queue (blocking receive)
    2.Log order reception (using existing logging functions)
    3.1-5 second delay (simulating food preparation)
    4.Log cooking activity (using existing logging functions)
    5.Complete the order (log completion)
    6.Send completed order to message queue
    7.Loop back (continuous work)
*/

// Each chef process runs independently
void chef_process(int chef_id, int msgid) {
  pid_t chef_pid = getpid();
  struct order msg;
  
  printf("\n=== Chef Process %d (PID: %d) started ===\n\n", chef_id, chef_pid);
  
  while (1) { // Infinite loop for continuous work (process runs until terminated)
    // Receive order
    if (receive_order_message(msgid, &msg) == -1) { // Gets ANY order from queue
      printf("Chef %d: Failed to receive order\n", chef_id);
      break;
    }
    
    chef_order_from_customer(chef_pid, msg.content); // Logs order reception
    printf("Chef %d: Received order: %s\n\n", chef_id, msg.content);// Print confirmation
    
    
    // Simulate cooking (1-5 seconds)
    int cooking_time = delay_function(1, 5); // Random delay
    chef_cooking(chef_pid, cooking_time);
    sleep(cooking_time); // Simulate cooking
    
    // Complete the order
    chef_completed_order(chef_pid, msg.content); // Logs completion
    printf("Chef %d: Completed order: %s\n", chef_id, msg.content); // print confirmation
    
    // Send completed order to waiter
    if (send_completed_order_message(msgid, msg.content) == -1) { // error handling
      printf("Chef %d: Failed to send completed order\n", chef_id);
      break;
    }
    
    printf("Chef %d: Completed order sent to waiter\n\n", chef_id); // Comfirmation log
    
  } // Loop back to recieve the next order
  
  printf("=== Chef Process %d finished ===\n", chef_id);
}

/*
   : Waiter process implementation
*/

// Each waiter process run independently
void waiter_process(int msgid) {
  pid_t waiter_pid = getpid();
  struct order msg;
  
  printf("\n=== Waiter Process (PID: %d) started ===\n\n", waiter_pid);
    
  // Send initial menus to all customers
  for (int i = 0; i < num_customers; i++) {
    waiter_delivered_menu(waiter_pid); // Logs menu delivery
    if (send_menu_message(msgid, "Menu delivered") == -1) {  // error handling
      printf("Waiter: Failed to send menu to customer %d\n", i + 1);
    } else {
      printf("Waiter: Menu sent to customer %d\n\n", i + 1); // print confirmation
    }
    sleep(1); // Brief pause between menu deliveries
  }
  
  printf("\nWaiter: All initial menus delivered. Waiting for completed orders...\n\n"); // Transition message
    
  while (1) { // Infinite loop 
    // Receive completed order
    if (receive_completed_order_message(msgid, &msg) == -1) { // error handling
      printf("Waiter: Failed to receive completed order\n");
      break;
    }
    
    printf("\nWaiter: Received completed order: %s\n", msg.content); // Print confirmation
    
    // Deliver the completed order
    waiter_now_delivering(waiter_pid, 2); // Logs delivery start
    sleep(2); // Simulates delivery
    
    waiter_delivered_order(waiter_pid, msg.content); // Logs order delivered
    printf("Waiter: Order delivered to customer\n"); // Print confirmation
    
    // Send menu to message queue (any waiting customer will receive it)
    waiter_delivered_menu(waiter_pid);
    if (send_menu_message(msgid, "Menu delivered") == -1) { // error handling
      printf("Waiter: Failed to send menu\n");
      break; // Break on error to avoid infinite loop with failures
    } else {
      printf("Waiter: Menu sent to message queue\n\n");
    }
  }
  
  printf("=== Waiter Process finished ===\n");
}



/*
   Message Type in my System
    MENU_TYPE (1): Waiter → Customer (menu delivery)
    ORDER_TYPE (2): Customer → Chef (order placed)
    ORDER_COMPLETE_TYPE (3): Chef → Waiter (order ready)
*/

/*
  Round-robin logic:
  customer_counter = (customer_counter + 1) % num_customers;
    If num_customers = 3:
      Initial: customer_counter = 0
      After 1st: (0 + 1) % 3 = 1
      After 2nd: (1 + 1) % 3 = 2
      After 3rd: (2 + 1) % 3 = 0 (wraps)
*/