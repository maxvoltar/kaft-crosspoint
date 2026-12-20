#include "BookThumbs.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Memory.h>
#include <Txt.h>
#include <Xtc.h>

namespace bookthumbs {

bool hasCoverThumb(const std::string& book) {
  return (FsHelpers::hasReflowableBookExtension(book) && !Txt::isTxtOrMd(book)) || FsHelpers::hasXtcExtension(book);
}

std::string thumbPath(const std::string& book, const int pixels) {
  if (FsHelpers::hasXtcExtension(book)) {
    const auto xtc = makeUniqueNoThrow<Xtc>(book, "/.crosspoint");
    return xtc ? xtc->getThumbBmpPath(pixels) : std::string();
  }
  if (!hasCoverThumb(book)) return {};
  const auto epub = makeUniqueNoThrow<Epub>(book, "/.crosspoint");
  return epub ? epub->getThumbBmpPath(pixels) : std::string();
}

Result make(const std::string& book, const int pixels) {
  bool made = false;
  if (FsHelpers::hasXtcExtension(book)) {
    const auto xtc = makeUniqueNoThrow<Xtc>(book, "/.crosspoint");
    if (!xtc) return Result::NoMemory;
    made = xtc->load() && xtc->generateThumbBmp(pixels);
  } else {
    const auto epub = makeUniqueNoThrow<Epub>(book, "/.crosspoint");
    if (!epub) return Result::NoMemory;
    made = epub->load(false, true) ? epub->generateThumbBmp(pixels) : epub->generateThumbBmpFromSource(pixels);
  }
  return made ? Result::Made : Result::Failed;
}

bool makeOrMark(const std::string& book, const std::string& thumb, const int pixels, Result* result) {
  const Result made = make(book, pixels);
  if (result) *result = made;
  if (made == Result::Failed && !Storage.exists(thumb.c_str())) {
    // A book that fails early has no cache folder yet.
    Storage.ensureDirectoryExists(thumb.substr(0, thumb.rfind('/')).c_str());
    HalFile marker;
    if (Storage.openFileForWrite("LIB", thumb, marker)) marker.close();
  }
  return Storage.exists(thumb.c_str());
}

}  // namespace bookthumbs
