// AmiWargus: LAN game discovery (mDNS) is not available on AmigaOS in the first version.
// Replaces src/network/mdns_wrapper.cpp: nothing is announced and no servers are found.

#include "mdns_wrapper.h"

MDNS::~MDNS() {}

void MDNS::AnswerServerQueries() {}

void MDNS::QueryServers(std::function<void(char *)> callback)
{
	(void)callback;
}
