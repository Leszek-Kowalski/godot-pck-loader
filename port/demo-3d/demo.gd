extends Node3D

var elapsed := 0.0
var contacts := 0
var camera: Camera3D
var cube: MeshInstance3D
var ball: RigidBody3D
var status: Label
var _hud_time := 0.0
var _log_time := 0.0
var _camera_angle := 0.0
var _camera_radius := 10.0
var spin_enabled := true
var buttons_received := 0
var last_button := "none"

func _ready() -> void:
	var world := WorldEnvironment.new()
	world.environment = Environment.new()
	world.environment.background_mode = Environment.BG_COLOR
	world.environment.background_color = Color(0.035, 0.05, 0.085)
	world.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	world.environment.ambient_light_color = Color(0.7, 0.8, 1.0)
	world.environment.ambient_light_energy = 0.5
	add_child(world)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-50, -30, 0)
	light.light_energy = 1.5
	add_child(light)

	var floor_body := StaticBody3D.new()
	floor_body.position.y = -0.25
	var floor_shape := BoxShape3D.new()
	floor_shape.size = Vector3(18, 0.5, 18)
	var floor_collision := CollisionShape3D.new()
	floor_collision.shape = floor_shape
	floor_body.add_child(floor_collision)
	var floor_mesh := BoxMesh.new()
	floor_mesh.size = floor_shape.size
	_add_mesh(floor_body, floor_mesh, Color(0.15, 0.22, 0.32))
	add_child(floor_body)

	var box := BoxMesh.new()
	box.size = Vector3.ONE * 1.4
	cube = _add_mesh(self, box, Color(0.95, 0.16, 0.08))
	cube.position = Vector3(1.7, 1.4, 0)
	ball = RigidBody3D.new()
	ball.position = Vector3(-2, 4, 0)
	ball.contact_monitor = true
	ball.max_contacts_reported = 4
	ball.body_entered.connect(_on_contact)
	ball.physics_material_override = PhysicsMaterial.new()
	ball.physics_material_override.bounce = 0.75
	var sphere := SphereMesh.new()
	sphere.radius = 0.55
	sphere.height = 1.1
	_add_mesh(ball, sphere, Color(0.1, 0.8, 0.6))
	var sphere_collision := CollisionShape3D.new()
	sphere_collision.shape = SphereShape3D.new()
	sphere_collision.shape.radius = sphere.radius
	ball.add_child(sphere_collision)
	add_child(ball)

	camera = Camera3D.new()
	camera.position = Vector3(8, 6, 10)
	add_child(camera)
	camera.look_at(Vector3(0, 1, 0))
	camera.current = true
	var canvas := CanvasLayer.new()
	add_child(canvas)
	status = Label.new()
	status.position = Vector2(24, 24)
	status.size.x = 1800
	status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	status.add_theme_font_size_override("font_size", 26)
	canvas.add_child(status)
	_update_status()
	print("PS4 DS4 DEMO 00.17 FALLBACK READY: standard Godot input, camera/cube movement, Cross launches ball. No automatic quit.")

func _add_mesh(parent: Node3D, mesh: Mesh, color: Color) -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	instance.mesh = mesh
	var material := StandardMaterial3D.new()
	material.albedo_color = color
	material.roughness = 0.65
	instance.material_override = material
	parent.add_child(instance)
	return instance

func _on_contact(_body: Node) -> void:
	contacts += 1

func _physics_process(_delta: float) -> void:
	if ball.sleeping:
		ball.apply_central_impulse(Vector3(0, 6, 0))

func _stick(axis: int) -> float:
	var value := Input.get_joy_axis(0, axis)
	return value if absf(value) > 0.15 else 0.0

func _unhandled_input(event: InputEvent) -> void:
	if not event is InputEventJoypadButton or not event.pressed:
		return
	buttons_received += 1
	last_button = str(event.button_index)
	if event.button_index == JOY_BUTTON_A:
		ball.apply_central_impulse(Vector3(0, 8, 0))
	elif event.button_index == JOY_BUTTON_B:
		spin_enabled = not spin_enabled
	elif event.button_index == JOY_BUTTON_X:
		ball.linear_velocity = Vector3.ZERO
		ball.angular_velocity = Vector3.ZERO
		ball.position = Vector3(-2, 4, 0)
		ball.sleeping = false
	print("DS4 button event: index=", event.button_index, " total=", buttons_received)

func _process(delta: float) -> void:
	elapsed += delta
	if spin_enabled:
		cube.rotation += Vector3(delta * 0.4, delta * 0.7, 0)
	_camera_angle += delta * (0.12 + _stick(JOY_AXIS_LEFT_X) * 1.8)
	_camera_radius = clampf(_camera_radius + _stick(JOY_AXIS_LEFT_Y) * delta * 6, 4, 16)
	cube.position.x = clampf(cube.position.x + _stick(JOY_AXIS_RIGHT_X) * delta * 4, -7, 7)
	cube.position.z = clampf(cube.position.z + _stick(JOY_AXIS_RIGHT_Y) * delta * 4, -7, 7)
	camera.position = Vector3(sin(_camera_angle) * _camera_radius, 6, cos(_camera_angle) * _camera_radius)
	camera.look_at(Vector3(0, 1, 0))
	_hud_time += delta
	_log_time += delta
	if _hud_time >= 0.5:
		_hud_time = 0.0
		_update_status()
	if _log_time >= 10.0:
		_log_time = 0.0
		print("3D DEMO: seconds=", int(elapsed), " fps=", Engine.get_frames_per_second(), " contacts=", contacts, " ball_y=", ball.position.y)

func _update_status() -> void:
	status.text = "GODOT PS4 PCK LOADER 00.17 — FALLBACK DEMO\nPack: %s\nFPS: %d   Runtime: %ds   Floor contacts: %d\nPads: %d   Button events: %d   Last button: %s\nLeft stick: camera   Right stick: cube\nCross: launch ball   Circle: toggle spin   Square: reset ball\nL2: %.2f   R2: %.2f   No automatic quit. TV fallback. Load PSVR demo pack for headset mode." % [OS.get_environment("GODOT_PS4_PACK_STATUS"), Engine.get_frames_per_second(), int(elapsed), contacts, Input.get_connected_joypads().size(), buttons_received, last_button, Input.get_joy_axis(0, JOY_AXIS_TRIGGER_LEFT), Input.get_joy_axis(0, JOY_AXIS_TRIGGER_RIGHT)]
