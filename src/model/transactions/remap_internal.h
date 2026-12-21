#pragma once
#include "jubelle/model/property.h"
#include <map>
namespace jubelle::model::detail {
using IdRemap = std::map<Id, Id>;
void remap_object(Object& object, const IdRemap& map);
core::Result<PropertyValue> read_data_property(const ObjectData& data, Property property) noexcept;
} // namespace jubelle::model::detail
