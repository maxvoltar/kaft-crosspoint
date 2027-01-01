#pragma once

namespace freeink {
class SecureHttpClient;
}

namespace syncServerTrust {
// How a connection to the chosen sync server checks who answers. NextBook hands out a password while
// pairing, so its certificate has to be right; the other servers are not checked, as before.
void apply(freeink::SecureHttpClient& http);
}  // namespace syncServerTrust
