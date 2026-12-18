-- Minimal bindings needed by CorsixTH endconditions.lua.
strict_declare_global "cth_require"
function cth_require(name)
  assert(name == "reputation")
  return ReputationAccount
end

strict_declare_global "list_to_set"
function list_to_set(values)
  local result = {}
  for _, value in ipairs(values) do result[value] = true end
  return result
end

-- A standalone custom layout has neither a campaign level nor campaign info.
strict_declare_global "start_free_build"
function start_free_build()
  local world = {free_build_mode = true}
  world.end_conditions = EndConditions({}, nil, world.free_build_mode)
  assert(world.end_conditions:checkEndGame({}) == "nothing")
  return world
end
