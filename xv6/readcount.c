#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"

int
main(int argc, char *argv[])
{
  int fd;
  char buf[100];
  int initial_count, final_count;
  
  // Get initial read count
  initial_count = getreadcount();
  printf("Initial read count: %d\n", initial_count);
  
  // Create a test file with some content
  fd = open("testfile.txt", O_CREATE | O_WRONLY);
  if(fd < 0) {
    printf("Failed to create test file\n");
    exit(1);
  }
  
  // Write 100 bytes to the file
  for(int i = 0; i < 100; i++) {
    buf[i] = 'A' + (i % 26);  // Fill with letters A-Z repeatedly
  }
  
  if(write(fd, buf, 100) != 100) {
    printf("Failed to write to test file\n");
    close(fd);
    exit(1);
  }
  close(fd);
  
  // Now open the file for reading
  fd = open("testfile.txt", O_RDONLY);
  if(fd < 0) {
    printf("Failed to open test file for reading\n");
    exit(1);
  }
  
  // Read 100 bytes from the file
  if(read(fd, buf, 100) != 100) {
    printf("Failed to read from test file\n");
    close(fd);
    exit(1);
  }
  close(fd);
  
  // Get final read count
  final_count = getreadcount();
  printf("Final read count: %d\n", final_count);
  
  // Verify the increase
  int difference = final_count - initial_count;
  printf("Difference: %d bytes\n", difference);
  
  if(difference >= 100) {
    printf("SUCCESS: Read count increased by at least 100 bytes\n");
  } else {
    printf("ERROR: Read count did not increase as expected\n");
  }
  
  // Clean up the test file
  unlink("testfile.txt");
  
  exit(0);
}
