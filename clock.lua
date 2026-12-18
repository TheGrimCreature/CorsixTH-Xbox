-- Standalone Xbox calendar exercise. Each map starts a fresh calendar.
local current = Date()
assert(class.is(current, Date))
assert(Date(1, 12, 31, 49):plusHours(1):year() == 2)
assert(Date(1, 2, 28):plusDays(1):monthOfYear() == 3)

return function(hours, reset)
  if reset then current = Date() end
  if hours > 0 then current = current:plusHours(hours) end
  return current:year(), current:monthOfYear(), current:dayOfMonth(), current:hourOfDay()
end
