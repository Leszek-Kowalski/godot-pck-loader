extends SceneTree

func _initialize() -> void:
	call_deferred("run_test")

func button(index: int, pressed: bool) -> void:
	var event := InputEventJoypadButton.new()
	event.device = 0
	event.button_index = index
	event.pressed = pressed
	Input.parse_input_event(event)
	Input.flush_buffered_events()

func run_test() -> void:
	OS.set_environment("GODOT_PS4_PACK_STATUS", "Test unsupported pack: Godot 3.5.1")
	var scene := load("res://main.tscn").instantiate() as Node3D
	get_root().add_child(scene)
	current_scene = scene
	await physics_frame
	button(JOY_BUTTON_A, true)
	button(JOY_BUTTON_A, false)
	await physics_frame
	assert(scene.buttons_received == 1)
	assert(scene.ball.linear_velocity.y > 0.0)
	button(JOY_BUTTON_B, true)
	button(JOY_BUTTON_B, false)
	assert(not scene.spin_enabled)
	var start_x: float = scene.cube.position.x
	var motion := InputEventJoypadMotion.new()
	motion.device = 0
	motion.axis = JOY_AXIS_RIGHT_X
	motion.axis_value = 1.0
	Input.parse_input_event(motion)
	Input.flush_buffered_events()
	for i in range(12):
		await physics_frame
	assert(scene.cube.position.x > start_x + 0.1)
	motion.axis_value = 0.0
	Input.parse_input_event(motion)
	Input.flush_buffered_events()
	scene.ball.sleeping = true
	button(JOY_BUTTON_X, true)
	button(JOY_BUTTON_X, false)
	assert(scene.buttons_received == 3)
	assert(not scene.ball.sleeping)
	assert(scene.ball.position.distance_to(Vector3(-2, 4, 0)) < 0.1)
	scene._update_status()
	assert("GODOT PS4 PCK LOADER 00.17" in scene.status.text and "FALLBACK DEMO" in scene.status.text)
	assert("TV fallback. Load PSVR demo pack for headset mode." in scene.status.text)
	assert("Button events: 3" in scene.status.text)
	assert("Pack: Test unsupported pack: Godot 3.5.1" in scene.status.text)
	scene.queue_free()
	await process_frame
	await process_frame
	print("DS4_DEMO_TEST PASS: dispatched joypad events, Cross impulse, Circle toggle, Square reset, right-stick movement and HUD")
	quit(0)
