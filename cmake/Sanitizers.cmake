# Plumbing for PACKETPULSE_SANITIZE=thread|address. Applies -fsanitize flags to
# every target created after this is invoked, via a global compile/link option.
function(packetpulse_enable_sanitizers)
    if(NOT PACKETPULSE_SANITIZE)
        return()
    endif()

    if(PACKETPULSE_SANITIZE STREQUAL "thread")
        add_compile_options(-fsanitize=thread -g -O1)
        add_link_options(-fsanitize=thread)
    elseif(PACKETPULSE_SANITIZE STREQUAL "address")
        add_compile_options(-fsanitize=address,undefined -g -O1 -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "unknown PACKETPULSE_SANITIZE value: ${PACKETPULSE_SANITIZE} (expected thread|address)")
    endif()
endfunction()
