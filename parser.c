#include "parser.h"
#include <string.h>

/* 
Turns a stream of bytes arriving on a socket into individual messages. 
"must be careful not to block when it has already received a complete message"
"should also not assume that each call to read() will result in exactly one message"
*/

