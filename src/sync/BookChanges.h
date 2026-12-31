#pragma once

#include <cstdint>
#include <string>

class SyncRequest;

// Finished marks and star ratings the CrossPoint Sync server has not heard about yet
// (/.crosspoint/book_changes.json), kept until a sync delivers them. One entry per book holds the
// latest of each. Recorded only while signed in to a server that is not plain KOSync, and sent only
// when that server offers the CrossPoint Sync extensions.
namespace bookChanges {

// title is the book's own; it may be empty when the server already knows the book.
void noteFinished(const std::string& bookPath, const std::string& title, const std::string& author, bool finished);
// Half stars; 0 removes the rating.
void noteRating(const std::string& bookPath, const std::string& title, const std::string& author, uint8_t halves);

bool pending();

// Going online only for these changes stops after a few sleeps without success, until there is a new
// change; a sync of a book still sends them. countTry() goes before each such sleep.
bool worthTrying();
void countTry();

// Sends what is waiting, oldest first and a bounded number at a time; the rest stays for the next sync.
// The caller has checked that the server offers the extensions.
bool send(SyncRequest& sync);

}  // namespace bookChanges
