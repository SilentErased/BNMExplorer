# Native binding index

Generated from the sources. Behaviour and signatures: `../llms.txt`.

## lua_audio.hpp

- `decode` -> `l_audio_decode`
- `formats` -> `l_audio_formats`
- `load` -> `l_audio_load`
- `play` -> `l_audio_play`
- `restore_mic` -> `l_audio_restore_mic`
- `route_to_mic` -> `l_audio_route_mic`
- `stop` -> `l_audio_stop`

## lua_hooks.hpp

- `disable_method_hook` -> `l_unhook_method`
- `get_hook` -> `l_get_hook`
- `has_method_hook` -> `l_has_method_hook`
- `hook_caller` -> `l_hook_caller`
- `hook_list` -> `l_hook_list`
- `hook_method` -> `l_hook_method`
- `hook_original` -> `l_hook_original`
- `set_hook_callback` -> `l_set_hook_callback`
- `unhook_all_methods` -> `l_unhook_all_methods`
- `unhook_method` -> `l_unhook_method`

## lua_objects.hpp

- `add_component` -> `l_ref_add_component`
- `debug_info` -> `l_ref_debug_info`
- `destroy` -> `l_ref_destroy`
- `find_objects` -> `l_ref_find_objects`
- `get_class` -> `l_ref_get_class`
- `get_component` -> `l_ref_get_component`
- `get_component_in_children` -> `l_ref_get_component_in_children`
- `get_field` -> `l_ref_get_field`
- `get_method` -> `l_ref_get_method`
- `get_name` -> `l_method_get_name`
- `get_param_count` -> `l_method_get_param_count`
- `get_return_type` -> `l_method_get_return_type`
- `invoke` -> `l_method_invoke`
- `is_valid` -> `l_method_is_valid`
- `is_valid` -> `l_ref_is_valid`
- `new` -> `l_ref_new`
- `set_field` -> `l_ref_set_field`
- `set_instance` -> `l_method_set_instance`

## lua_reflect.hpp

- `class_info` -> `l_ref_class_info`
- `dump` -> `l_ref_dump`
- `dump_class` -> `l_dump_class`
- `find_classes` -> `l_find_classes`
- `find_fields` -> `l_find_fields`
- `find_members` -> `l_find_members`
- `find_methods` -> `l_find_methods`
- `find_properties` -> `l_find_properties`
- `list_assemblies` -> `l_list_assemblies`
- `list_classes` -> `l_list_classes`
- `list_fields` -> `l_ref_list_fields`
- `list_interfaces` -> `l_ref_list_interfaces`
- `list_members` -> `l_ref_list_members`
- `list_methods` -> `l_ref_list_methods`
- `list_nested` -> `l_ref_list_nested`
- `list_parents` -> `l_ref_list_parents`
- `list_properties` -> `l_ref_list_properties`

## lua_signal.hpp

- `camera_diagnostics` -> `l_signal_camera_diagnostics`
- `camera_status` -> `l_signal_camera_status`
- `cameras` -> `l_signal_cameras`
- `keyboard` -> `l_signal_keyboard`
- `mouse_down` -> `l_signal_mouse_down`
- `mouse_move` -> `l_signal_mouse_move`
- `mouse_up` -> `l_signal_mouse_up`
- `mouse_wheel` -> `l_signal_mouse_wheel`
- `push_frame` -> `l_signal_push_frame`
- `refresh_cameras` -> `l_signal_refresh_cameras`
- `reset_view` -> `l_signal_reset_view`
- `select_camera` -> `l_signal_select_camera`
- `selected_camera` -> `l_signal_selected_camera`
- `set_codec` -> `l_signal_set_codec`
- `set_view_rotation` -> `l_signal_set_view_rotation`
- `start_camera` -> `l_signal_start_camera`
- `stop_camera` -> `l_signal_stop_camera`

## lua_stdlib.hpp

- `__index` -> `l_json_index`
- `__index` -> `l_mem_index`
- `arshift` -> `l_bit_arshift`
- `band` -> `l_bit_band`
- `bnot` -> `l_bit_bnot`
- `bor` -> `l_bit_bor`
- `bxor` -> `l_bit_bxor`
- `debug_pcall` -> `l_dev_debug_pcall`
- `decode` -> `l_b64_decode_fn`
- `decode` -> `l_json_decode`
- `delete` -> `l_fs_delete`
- `encode` -> `l_b64_encode_fn`
- `encode` -> `l_json_encode`
- `exists` -> `l_fs_exists`
- `get` -> `l_http_get`
- `get_async` -> `l_http_get_async`
- `guard` -> `l_dev_guard`
- `guard_calls` -> `l_dev_guard_calls`
- `info` -> `l_dev_info`
- `list` -> `l_fs_list`
- `log_clear` -> `l_dev_log_clear`
- `log_path` -> `l_dev_log_path`
- `lshift` -> `l_bit_lshift`
- `main_tasks` -> `l_dev_main_tasks`
- `mkdir` -> `l_fs_mkdir`
- `nop` -> `l_mem_nop`
- `pack` -> `l_pack_pack`
- `post` -> `l_http_post`
- `post_async` -> `l_http_post_async`
- `read` -> `l_fs_read`
- `read16` -> `l_mem_read16`
- `read32` -> `l_mem_read32`
- `read64` -> `l_mem_read64`
- `read8` -> `l_mem_read8`
- `read_bytes` -> `l_mem_read_bytes`
- `read_double` -> `l_mem_read_double`
- `read_float` -> `l_mem_read_float`
- `read_floats` -> `l_mem_read_floats`
- `read_string` -> `l_mem_read_string`
- `request` -> `l_http_request`
- `request_async` -> `l_http_request_async`
- `rshift` -> `l_bit_rshift`
- `self_test` -> `l_dev_self_test`
- `set_ca_file` -> `l_http_set_ca_file`
- `set_ssl_verify` -> `l_http_set_ssl_verify`
- `size` -> `l_fs_size`
- `unpack` -> `l_pack_unpack`
- `write` -> `l_fs_write`
- `write16` -> `l_mem_write16`
- `write32` -> `l_mem_write32`
- `write64` -> `l_mem_write64`
- `write8` -> `l_mem_write8`
- `write_bytes` -> `l_mem_write_bytes`
- `write_double` -> `l_mem_write_double`
- `write_float` -> `l_mem_write_float`
- `write_floats` -> `l_mem_write_floats`

## lua_xr.hpp

- `get_bool_feature` -> `l_xr_get_bool_feature`
- `get_float_feature` -> `l_xr_get_float_feature`
- `get_vector2_feature` -> `l_xr_get_vector2_feature`
- `is_available` -> `l_xr_is_available`
- `send_haptic_impulse` -> `l_xr_send_haptic_impulse`

## luabnm.hpp

- `__add` -> `l_vec_add`
- `__call` -> `l_method_call`
- `__div` -> `l_vec_div`
- `__eq` -> `l_ref_eq`
- `__eq` -> `l_vec_eq`
- `__gc` -> `l_method_gc`
- `__gc` -> `l_ref_gc`
- `__index` -> `l_method_index`
- `__index` -> `l_ref_index`
- `__index` -> `l_scene_index`
- `__mul` -> `l_vec_mul`
- `__newindex` -> `l_ref_newindex`
- `__sub` -> `l_vec_sub`
- `__tostring` -> `l_method_tostring`
- `__tostring` -> `l_ref_tostring`
- `__tostring` -> `l_vec_tostring`
- `__unm` -> `l_vec_unm`
- `distance` -> `l_vec_distance`
- `dot` -> `l_vec_dot`
- `find_object` -> `l_scene_find_object`
- `find_objects_of_type` -> `l_scene_find_objects_of_type`
- `get_objects` -> `l_scene_get_objects`
- `invalidate_cache` -> `l_scene_invalidate_cache`
- `length` -> `l_vec_length`
- `normalized` -> `l_vec_normalized`
