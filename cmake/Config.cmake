
function(set_target_config target_name)
     
    target_compile_definitions(${target_name} PRIVATE
     CONFIG_MAX_LEVEL_DIFFICULTY=15
     CONFIG_LEVELS_TO_INCREASE_DIFFUCLTY=2
     CONFIG_SPEED_INCREASE_PER_LEVEL=25
     CONFIG_MAX_PLAYER_SPEED=260
     )
endfunction()