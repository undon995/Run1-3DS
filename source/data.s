@ Original data embedded in the program
    .section .rodata
    .balign 16
    .global t3x_stars
t3x_stars:
    .incbin "../build/stars.t3x"
    .global t3x_stars_end
t3x_stars_end:
    .balign 16
    .global t3x_menu
t3x_menu:
    .incbin "../build/menu.t3x"
    .global t3x_menu_end
t3x_menu_end:
    .balign 16
    .global t3x_select
t3x_select:
    .incbin "../build/select.t3x"
    .global t3x_select_end
t3x_select_end:
    .balign 16
    .global t3x_credits
t3x_credits:
    .incbin "../build/credits.t3x"
    .global t3x_credits_end
t3x_credits_end:
    .balign 16
    .global t3x_pause_adv
t3x_pause_adv:
    .incbin "../build/pause_adv.t3x"
    .global t3x_pause_adv_end
t3x_pause_adv_end:
    .balign 16
    .global t3x_pause_inf
t3x_pause_inf:
    .incbin "../build/pause_inf.t3x"
    .global t3x_pause_inf_end
t3x_pause_inf_end:
    .balign 16
    .global t3x_done_adv
t3x_done_adv:
    .incbin "../build/done_adv.t3x"
    .global t3x_done_adv_end
t3x_done_adv_end:
    .balign 16
    .global t3x_done_inf
t3x_done_inf:
    .incbin "../build/done_inf.t3x"
    .global t3x_done_inf_end
t3x_done_inf_end:
    .balign 16
    .global t3x_done_int
t3x_done_int:
    .incbin "../build/done_int.t3x"
    .global t3x_done_int_end
t3x_done_int_end:
    .balign 16
    .global t3x_unlock
t3x_unlock:
    .incbin "../build/unlock.t3x"
    .global t3x_unlock_end
t3x_unlock_end:
    .balign 16
    .global t3x_chars0
t3x_chars0:
    .incbin "../build/chars0.t3x"
    .global t3x_chars0_end
t3x_chars0_end:
    .balign 16
    .global t3x_chars1
t3x_chars1:
    .incbin "../build/chars1.t3x"
    .global t3x_chars1_end
t3x_chars1_end:
    .balign 16
    .global t3x_starter0
t3x_starter0:
    .incbin "../build/starter0.t3x"
    .global t3x_starter0_end
t3x_starter0_end:
    .balign 16
    .global t3x_starter1
t3x_starter1:
    .incbin "../build/starter1.t3x"
    .global t3x_starter1_end
t3x_starter1_end:
    .balign 16
    .global t3x_starter2
t3x_starter2:
    .incbin "../build/starter2.t3x"
    .global t3x_starter2_end
t3x_starter2_end:
    .balign 16
    .global t3x_ui
t3x_ui:
    .incbin "../build/ui.t3x"
    .global t3x_ui_end
t3x_ui_end:
    .balign 16
    .global run_music_pcm_start
run_music_pcm_start:
    .incbin "../assets/original_run_music_22050_mono_s16le.pcm"
    .global run_music_pcm_end
run_music_pcm_end:
    .balign 16
    .global beep_light_start
beep_light_start:
    .incbin "../assets/beep_light.pcm"
    .global beep_light_end
beep_light_end:
    .balign 16
    .global beep_go_start
beep_go_start:
    .incbin "../assets/beep_go.pcm"
    .global beep_go_end
beep_go_end:
    .balign 4
