CS 214 - Project 4: Network File Service

Partners:
Vishesh Patel (vp762)
Bahaa Elattar (bae58)

Project Overview

The software we developed, nfsd, is a server application which enables the client to connect to the particular port number and read or write the file on the specified directory. It takes the port number and the directory name as its arguments. The software is compatible with the following commands – LI, OP, RE, WR, CL.

The server handles many clients and more than one open file for each client at a time. The pthreads package is used for handling the connections independently. Every client will have its own list of open files, which records the client file descriptor, access mode, and server file descriptor.

The filestate code is used to record the number of readers and writers currently using a file. We utilize a mutex lock whenever we access these shared values to prevent different threads from modifying them at the same time. While multiple clients are allowed to read the same file, a writer is not allowed to write a file that is being written or read by other clients.

Problems We Ran Into and Fixes

The first problem was parsing the messages. The protocol employs vertical bar characters as field separators instead of spaces or newline characters. We adapted our parser to employ these delimiters and the designated number of bytes for the body of a WR message. This way, it is possible to write messages that contain vertical bars or zero bytes.

The client loop should be modified in such a way that the message is received completely before any further reading is done from the socket. The receive buffer size can increase as required, and any leftover byte should be preserved for the next message.

The networking headers could not be located while building on Windows. We tried WSL to build the program via make command without any warning or error message. While performing the test with the help of netcat utility, we saw that pressing Enter was inserting a newline character which is not there in the protocol. Therefore, we changed to Python socket tests to send the exact number of bytes and to get a complete response as well.

Testing Strategy and Results

Test.txt was initially created that consisted of 'hello world' and a new line, and LI was used to check the directory listing. We then tried opening a file in write mode, writing 'hello!', closing it, re-opening in read mode, and reading beyond the EOF. Seven basic tests passed including TX|0|| when reading beyond the EOF.

In relation to concurrency, two clients were joined together, and the same file was opened by each for reading. It was verified that write would not be allowed when there are readers (ER|13|), and also both read and write would not be allowed in case any other client had the file opened for writing (ER|14|). Two different files were opened from one client, and it was tested that opening of file is possible after closing it.

We used a series of separate open requests to test fragmented messages. In addition, we used multiple requests of type "read" and "close" to ensure that all complete messages were handled by the server. We used an invalid descriptor, a non-existing file name, and binary message containing a vertical bar and a null byte. We disconnected a client after having opened a file and ensured that other clients could access the same file. All tests passed successfully.

Running the Program and Tests

Compile the program on Linux using make. Create a directory named files and start the server with:

    mkdir -p files
    ./nfsd 15000 files

In a separate terminal window, the client is able to reach the server by using the command nc localhost 15000. The commands that should be entered have to be done without any additional new lines. In the case of the Python socket testing that was done during development, the protocols are sent to localhost at port 15000 and then compared to the expected bytes.

We also conducted further tests with a 10K bytes file in order to confirm that messages exceeding the size of the original buffer were managed properly. We conducted tests with duplicate file descriptors, directory listing with open files, empty files, zero byte writes, invalid message lengths. We connected 30 clients at once to test concurrency. We also confirmed that concurrent readers of the same file could maintain their own position in reading and opening of the existing file in write mode would truncate its content.

Notes

There may be fewer bytes returned in read operations than expected and never more than 65536 bytes per response. The server supports regular files only and doesn’t follow symbolic links while opening files. Irreparable malformed message framing leads to the sending of error response followed by the termination of connection. We utilized error codes from the assignment.

All of the tests described above passed in WSL.