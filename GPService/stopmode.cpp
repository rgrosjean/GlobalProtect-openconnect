#include <csignal>

#include "stopmode.h"

int openconnectStopSignal(StopRequest request)
{
    switch (request) {
    case StopRequest::SignOut:
        return SIGTERM;
    case StopRequest::Disconnect:
    case StopRequest::ServiceStop:
        break;
    }
    return SIGHUP;
}
