#include "codec.h"
#include "validation.h"

namespace contacts {
using detail::validName;
using detail::validNumber;

bool validFields(const Contact& contact) {
  return validName(contact.name) && validNumber(contact.number);
}

}
