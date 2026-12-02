extends Node3D

# KIX Jet Combat - mobile flight prototype.
# Flight simulation runs on the fixed physics tick; camera and HUD remain responsive.

const MAX_SPEED := 360.0
const ACCELERATION := 42.0
const MIN_LANDING_SPEED := 125.0
const GROUND_Y := -1.45
const MAX_ALTITUDE := 900.0

var plane: Node3D
var camera_pivot: Node3D
var camera: Camera3D
var aircraft_model: Node3D

var speed := 0.0
var throttle := 0.72
var vertical_velocity := 0.0
var gear_down := true
var crashed := false
var landed := false
var has_flown := false

var stick_value := Vector2.ZERO
var camera_drag_id := -1
var camera_last_position := Vector2.ZERO
var mouse_camera_drag := false
var camera_yaw := 0.0
var camera_pitch := deg_to_rad(-10.0)
var camera_distance := 18.0
var fov_values := [55.0, 68.0, 82.0]
var fov_index := 1

var hud: Label
var throttle_bar: ProgressBar
var speed_bar: ProgressBar
var status_label: Label
var joystick: TouchJoystick
var gear_button: Button
var view_button: Button
var restart_button: Button
var throttle_up_button: Button
var throttle_down_button: Button

class TouchJoystick extends Control:
	signal changed(value: Vector2)
	var value := Vector2.ZERO
	var active := false

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_STOP
		queue_redraw()

	func _gui_input(event: InputEvent) -> void:
		if event is InputEventScreenTouch:
			active = event.pressed
			if active:
				_update_value(event.position)
			else:
				value = Vector2.ZERO
				changed.emit(value)
			queue_redraw()
			accept_event()
		elif event is InputEventScreenDrag and active:
			_update_value(event.position)
			queue_redraw()
			accept_event()
		elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
			active = event.pressed
			if active:
				_update_value(event.position)
			else:
				value = Vector2.ZERO
				changed.emit(value)
			queue_redraw()
			accept_event()
		elif event is InputEventMouseMotion and active:
			_update_value(event.position)
			queue_redraw()
			accept_event()

	func _update_value(point: Vector2) -> void:
		var center := size * 0.5
		var radius := minf(size.x, size.y) * 0.38
		value = ((point - center) / radius).limit_length(1.0)
		changed.emit(value)

	func _draw() -> void:
		var center := size * 0.5
		var radius := minf(size.x, size.y) * 0.43
		draw_circle(center, radius, Color(0.04, 0.08, 0.12, 0.58))
		draw_arc(center, radius, 0.0, TAU, 48, Color(0.55, 0.82, 0.95, 0.85), 3.0)
		draw_circle(center + value * radius * 0.72, radius * 0.31, Color(0.12, 0.55, 0.78, 0.92))
		draw_arc(center + value * radius * 0.72, radius * 0.31, 0.0, TAU, 36, Color(0.82, 0.95, 1.0), 2.0)

func _ready() -> void:
	_build_world()
	_build_aircraft()
	_build_hud()
	_update_camera_transform()

func _build_world() -> void:
	var world := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = ProceduralSkyMaterial.new()
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.62, 0.70, 0.78)
	env.ambient_light_energy = 0.8
	world.environment = env
	add_child(world)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-48, -25, 0)
	sun.light_energy = 1.3
	add_child(sun)

	var ground := _make_box("Green terrain", Vector3(0, -2.0, -180), Vector3(1800, 1, 1600), Color(0.16, 0.39, 0.17))
	add_child(ground)
	var runway := _make_box("Airport runway", Vector3(0, GROUND_Y, -220), Vector3(32, 0.12, 650), Color(0.12, 0.13, 0.14))
	add_child(runway)
	for z in range(90, -541, -35):
		add_child(_make_box("Runway centre marking", Vector3(0, GROUND_Y + 0.08, z), Vector3(0.65, 0.04, 17), Color(0.92, 0.92, 0.84)))
	for side in [-1, 1]:
		add_child(_make_box("Runway edge", Vector3(side * 14.5, GROUND_Y + 0.09, -220), Vector3(0.5, 0.04, 650), Color(0.9, 0.9, 0.8)))

	# Distant simple hills give the pilot a visible horizon and scale.
	for i in range(12):
		var hill_x := -650.0 + float(i) * 118.0
		var hill := _make_box("Distant hill", Vector3(hill_x, -1.0, -520.0), Vector3(90, 48 + float((i * 7) % 28), 110), Color(0.20, 0.34, 0.19))
		add_child(hill)

func _make_box(label_text: String, pos: Vector3, box_size: Vector3, color: Color) -> MeshInstance3D:
	var mesh_instance := MeshInstance3D.new()
	mesh_instance.name = label_text
	var box := BoxMesh.new()
	box.size = box_size
	mesh_instance.mesh = box
	mesh_instance.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 0.95
	mesh_instance.material_override = mat
	return mesh_instance

func _build_aircraft() -> void:
	plane = Node3D.new()
	plane.name = "PlayerJet"
	plane.position = Vector3(0, 0.35, 0)
	add_child(plane)

	var aircraft_resource: Resource = load("res://models/f-16_fighting_falcon_-_fighter_jet_-_free.glb")
	if aircraft_resource is PackedScene:
		aircraft_model = (aircraft_resource as PackedScene).instantiate() as Node3D
		aircraft_model.name = "F16Model"
		plane.add_child(aircraft_model)
		aircraft_model.position = Vector3.ZERO
		aircraft_model.scale = Vector3.ONE
	else:
		push_error("F-16 GLB missing or could not be imported: res://models/f-16_fighting_falcon_-_fighter_jet_-_free.glb")
		aircraft_model = Node3D.new()
		plane.add_child(aircraft_model)

	camera_pivot = Node3D.new()
	camera_pivot.name = "IndependentLookRig"
	plane.add_child(camera_pivot)
	camera = Camera3D.new()
	camera.name = "ChaseCamera"
	camera.position = Vector3(0, 3.2, camera_distance)
	camera.fov = fov_values[fov_index]
	camera_pivot.add_child(camera)
	camera.current = true

func _build_hud() -> void:
	var layer := CanvasLayer.new()
	layer.name = "MobileHUD"
	add_child(layer)
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_PASS
	layer.add_child(root)

	var panel := PanelContainer.new()
	panel.position = Vector2(18, 16)
	panel.custom_minimum_size = Vector2(270, 116)
	root.add_child(panel)
	var column := VBoxContainer.new()
	panel.add_child(column)
	hud = Label.new()
	hud.text = "KIX JET COMBAT  |  F-16"
	hud.add_theme_font_size_override("font_size", 18)
	column.add_child(hud)
	speed_bar = ProgressBar.new()
	speed_bar.max_value = MAX_SPEED
	speed_bar.show_percentage = false
	speed_bar.custom_minimum_size = Vector2(235, 14)
	column.add_child(speed_bar)
	throttle_bar = ProgressBar.new()
	throttle_bar.max_value = 100
	throttle_bar.show_percentage = false
	throttle_bar.custom_minimum_size = Vector2(235, 10)
	column.add_child(throttle_bar)
	status_label = Label.new()
	status_label.text = "TOUCH LEFT: FLY  |  TOUCH RIGHT: LOOK"
	status_label.add_theme_font_size_override("font_size", 12)
	column.add_child(status_label)

	joystick = TouchJoystick.new()
	joystick.name = "FlightStick"
	joystick.position = Vector2(24, -202)
	joystick.size = Vector2(176, 176)
	joystick.anchor_top = 1.0
	joystick.anchor_bottom = 1.0
	joystick.changed.connect(_on_joystick_changed)
	root.add_child(joystick)

	throttle_up_button = _add_button(root, "THROTTLE +", Vector2(-174, -246), Vector2(154, 52))
	throttle_down_button = _add_button(root, "THROTTLE -", Vector2(-174, -187), Vector2(154, 52))
	gear_button = _add_button(root, "GEAR: DOWN", Vector2(-174, -128), Vector2(154, 52))
	view_button = _add_button(root, "RESET VIEW", Vector2(-174, -69), Vector2(154, 52))
	restart_button = _add_button(root, "RESTART FLIGHT", Vector2(-174, -310), Vector2(154, 52))
	restart_button.visible = false

	throttle_up_button.button_down.connect(func(): throttle = minf(1.0, throttle + 0.18))
	throttle_down_button.button_down.connect(func(): throttle = maxf(0.0, throttle - 0.18))
	gear_button.pressed.connect(_toggle_gear)
	view_button.pressed.connect(_cycle_camera)
	restart_button.pressed.connect(_restart)

func _add_button(parent: Control, caption: String, offset: Vector2, button_size: Vector2) -> Button:
	var button := Button.new()
	button.text = caption
	button.anchor_left = 1.0
	button.anchor_right = 1.0
	button.anchor_top = 1.0
	button.anchor_bottom = 1.0
	button.offset_left = offset.x
	button.offset_right = offset.x + button_size.x
	button.offset_top = offset.y
	button.offset_bottom = offset.y + button_size.y
	button.add_theme_font_size_override("font_size", 15)
	parent.add_child(button)
	return button

func _on_joystick_changed(value: Vector2) -> void:
	stick_value = value

func _input(event: InputEvent) -> void:
	if crashed:
		return
	var viewport_size := get_viewport().get_visible_rect().size
	if event is InputEventScreenTouch:
		if event.pressed and event.position.x > viewport_size.x * 0.48 and event.position.y < viewport_size.y - 270.0:
			camera_drag_id = event.index
			camera_last_position = event.position
		elif not event.pressed and event.index == camera_drag_id:
			camera_drag_id = -1
	elif event is InputEventScreenDrag and event.index == camera_drag_id:
		_update_camera_drag(event.position)
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_RIGHT:
		mouse_camera_drag = event.pressed
		camera_last_position = event.position
	elif event is InputEventMouseMotion and mouse_camera_drag:
		_update_camera_drag(event.position)

func _update_camera_drag(position: Vector2) -> void:
	var delta := position - camera_last_position
	camera_last_position = position
	camera_yaw = wrapf(camera_yaw - delta.x * 0.006, -PI, PI)
	camera_pitch = clampf(camera_pitch - delta.y * 0.0045, deg_to_rad(-65.0), deg_to_rad(25.0))
	_update_camera_transform()

func _update_camera_transform() -> void:
	if not is_instance_valid(camera_pivot):
		return
	camera_pivot.rotation = Vector3(camera_pitch, camera_yaw, 0.0)
	camera.position = Vector3(0, 3.2, camera_distance)

func _physics_process(delta: float) -> void:
	if crashed or landed:
		return

	# Stick up = nose up, stick left/right = bank.
	var pitch_command := -stick_value.y
	var roll_command := stick_value.x
	plane.rotation.x = clampf(plane.rotation.x + pitch_command * 0.78 * delta, deg_to_rad(-38.0), deg_to_rad(38.0))
	var target_bank := -roll_command * deg_to_rad(58.0)
	plane.rotation.z = lerp_angle(plane.rotation.z, target_bank, minf(1.0, delta * 3.2))
	plane.rotation.y += -sin(plane.rotation.z) * 0.62 * delta

	var target_speed := throttle * MAX_SPEED
	speed = move_toward(speed, target_speed, ACCELERATION * delta)
	if throttle < 0.02:
		speed = move_toward(speed, 0.0, 20.0 * delta)

	var forward := -plane.global_basis.z.normalized()
	var lift := clampf((speed - 82.0) / 185.0, 0.0, 1.25) * 11.0
	vertical_velocity += (lift - 4.8) * delta
	vertical_velocity = clampf(vertical_velocity, -42.0, 42.0)

	plane.global_position += forward * speed * delta
	plane.global_position.y += vertical_velocity * delta
	if plane.global_position.y > MAX_ALTITUDE:
		plane.global_position.y = MAX_ALTITUDE
		vertical_velocity = minf(vertical_velocity, 0.0)

	_check_ground_contact()
	_update_hud()

func _check_ground_contact() -> void:
	if plane.global_position.y > 0.35:
		if speed > 145.0:
			has_flown = true
		return

	var x_ok := absf(plane.global_position.x) < 13.0
	var z_ok := plane.global_position.z < 105.0 and plane.global_position.z > -545.0
	var on_runway := x_ok and z_ok

	# Hold the aircraft on the runway until takeoff speed and a nose-up input.
	if not has_flown and on_runway and gear_down:
		plane.global_position.y = 0.35
		if speed >= 170.0 and plane.rotation.x > 0.10:
			has_flown = true
			vertical_velocity = maxf(vertical_velocity, 1.5)
		else:
			vertical_velocity = 0.0
		return

	# Landing requires a runway approach, gear down, low speed and level attitude.
	if has_flown and on_runway and gear_down and speed <= MIN_LANDING_SPEED and absf(plane.rotation.x) < 0.18 and absf(plane.rotation.z) < 0.18:
		landed = true
		plane.global_position.y = 0.35
		speed = 0.0
		throttle = 0.0
		restart_button.visible = true
		status_label.text = "LANDED SAFELY  |  PRESS RESTART TO FLY"
	elif not on_runway or not gear_down or has_flown:
		_crash("GROUND IMPACT")
	else:
		plane.global_position.y = 0.35
		vertical_velocity = 0.0

func _update_hud() -> void:
	var altitude := maxf(0.0, plane.global_position.y - 0.35) * 10.0
	hud.text = "KIX JET COMBAT  |  F-16\nSPD  %03d km/h     ALT  %04d m" % [int(speed), int(altitude)]
	speed_bar.value = speed
	throttle_bar.value = throttle * 100.0
	if not landed:
		status_label.text = "THROTTLE %d%%  |  GEAR %s" % [int(throttle * 100.0), "DOWN" if gear_down else "UP"]

func _toggle_gear() -> void:
	gear_down = not gear_down
	gear_button.text = "GEAR: DOWN" if gear_down else "GEAR: UP"

func _cycle_camera() -> void:
	fov_index = (fov_index + 1) % fov_values.size()
	camera.fov = fov_values[fov_index]
	camera_yaw = 0.0
	camera_pitch = deg_to_rad(-10.0)
	_update_camera_transform()
	view_button.text = "VIEW %d°" % int(camera.fov)

func _crash(reason: String) -> void:
	crashed = true
	restart_button.visible = true
	status_label.text = reason + "  |  PRESS RESTART"

func _restart() -> void:
	plane.position = Vector3(0, 1.6, 0)
	plane.rotation = Vector3.ZERO
	speed = 0.0
	throttle = 0.72
	vertical_velocity = 0.0
	stick_value = Vector2.ZERO
	gear_down = true
	landed = false
	has_flown = false
	crashed = false
	camera_yaw = 0.0
	camera_pitch = deg_to_rad(-10.0)
	gear_button.text = "GEAR: DOWN"
	view_button.text = "RESET VIEW"
	restart_button.visible = false
	_update_camera_transform()
	_update_hud()
