extends Node3D

# KIX Jet Combat - Godot 4 mobile-first migration prototype.
# Temporary procedural aircraft; replace with imported OBJ/GLB model later.

var plane: Node3D
var camera: Camera3D
var speed := 0.0
var pitch_input := 0.0
var bank_input := 0.0
var gear_down := true
var crashed := false
var drag_origin := Vector2.ZERO
var dragging := false
var fov_values := [50.0, 62.0, 75.0, 88.0]
var fov_index := 2
var hud: Label
var speed_bar: ProgressBar
var gear_button: Button
var settings_button: Button
var restart_button: Button
var runway_end := -500.0

func _ready() -> void:
	_build_world()
	_build_aircraft()
	_build_hud()

func _build_world() -> void:
	var world := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = ProceduralSkyMaterial.new()
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.62, 0.70, 0.78)
	env.ambient_light_energy = 0.7
	world.environment = env
	add_child(world)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-48, -25, 0)
	sun.light_energy = 1.25
	add_child(sun)

	var ground := _make_box("Green terrain", Vector3(0, -2.0, -180), Vector3(1800, 1, 1600), Color(0.16, 0.39, 0.17))
	add_child(ground)

	var runway := _make_box("Airport runway", Vector3(0, -1.43, -220), Vector3(32, 0.12, 650), Color(0.12, 0.13, 0.14))
	add_child(runway)
	for z in range(90, -541, -35):
		var mark := _make_box("Runway centre marking", Vector3(0, -1.35, z), Vector3(0.65, 0.04, 17), Color(0.92, 0.92, 0.84))
		add_child(mark)
	for side in [-1, 1]:
		var edge := _make_box("Runway edge", Vector3(side * 14.5, -1.34, -220), Vector3(0.5, 0.04, 650), Color(0.9, 0.9, 0.8))
		add_child(edge)

func _make_box(label_text: String, pos: Vector3, size: Vector3, color: Color) -> MeshInstance3D:
	var mesh_instance := MeshInstance3D.new()
	mesh_instance.name = label_text
	var box := BoxMesh.new()
	box.size = size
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
	plane.position = Vector3(0, 0, 0)
	add_child(plane)

	_add_aircraft_box("Fuselage", Vector3(0, 0, 0), Vector3(1.25, 1.15, 9.0), Color(0.67, 0.70, 0.73))
	_add_aircraft_box("Nose", Vector3(0, 0.05, -5.0), Vector3(0.9, 0.9, 2.0), Color(0.78, 0.8, 0.82))
	_add_aircraft_box("Left wing", Vector3(-3.2, -0.12, 0.6), Vector3(6.4, 0.22, 2.7), Color(0.52, 0.57, 0.62))
	_add_aircraft_box("Tail wing", Vector3(0, 0.15, 3.7), Vector3(3.5, 0.18, 1.4), Color(0.52, 0.57, 0.62))
	_add_aircraft_box("Vertical tail", Vector3(0, 0.9, 3.5), Vector3(0.22, 1.7, 1.5), Color(0.48, 0.53, 0.58))
	_add_aircraft_box("Cockpit", Vector3(0, 0.72, -1.7), Vector3(0.85, 0.65, 1.8), Color(0.08, 0.22, 0.32))

	camera = Camera3D.new()
	camera.name = "ChaseCamera"
	camera.position = Vector3(0, 5.5, 13)
	camera.rotation_degrees = Vector3(-12, 0, 0)
	camera.fov = fov_values[fov_index]
	plane.add_child(camera)
	camera.current = true

func _add_aircraft_box(label_text: String, pos: Vector3, size: Vector3, color: Color) -> void:
	var part := _make_box(label_text, pos, size, color)
	plane.add_child(part)

func _build_hud() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	var panel := PanelContainer.new()
	panel.position = Vector2(18, 18)
	panel.custom_minimum_size = Vector2(300, 126)
	layer.add_child(panel)
	var column := VBoxContainer.new()
	panel.add_child(column)
	hud = Label.new()
	hud.text = "KIX JET COMBAT  |  TRAINING"
	hud.add_theme_font_size_override("font_size", 20)
	column.add_child(hud)
	speed_bar = ProgressBar.new()
	speed_bar.max_value = 100
	speed_bar.show_percentage = true
	column.add_child(speed_bar)
	var hint := Label.new()
	hint.text = "DRAG: STEER  |  GEAR: LANDING GEAR  |  FOV: CAMERA"
	hint.add_theme_font_size_override("font_size", 13)
	column.add_child(hint)

	var gear := Button.new()
	gear.text = "GEAR: DOWN"
	gear.position = Vector2(22, 610)
	gear.size = Vector2(180, 76)
	gear_button = gear
	gear.pressed.connect(_toggle_gear)
	layer.add_child(gear)

	var fov := Button.new()
	fov.text = "FOV: 75"
	fov.position = Vector2(220, 610)
	fov.size = Vector2(150, 76)
	settings_button = fov
	fov.pressed.connect(_cycle_fov)
	layer.add_child(fov)

	restart_button = Button.new()
	restart_button.text = "RESTART FLIGHT"
	restart_button.position = Vector2(500, 300)
	restart_button.size = Vector2(280, 90)
	restart_button.visible = false
	restart_button.pressed.connect(_restart)
	layer.add_child(restart_button)

func _unhandled_input(event: InputEvent) -> void:
	if crashed:
		return
	if event is InputEventScreenTouch:
		if event.pressed:
			drag_origin = event.position
			dragging = true
		else:
			dragging = false
	elif event is InputEventScreenDrag and dragging:
		var delta := event.position - drag_origin
		bank_input = clamp(delta.x / 220.0, -1.0, 1.0)
		pitch_input = clamp(-delta.y / 220.0, -1.0, 1.0)
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		dragging = event.pressed
		drag_origin = event.position
	elif event is InputEventMouseMotion and dragging:
		var delta := event.position - drag_origin
		bank_input = clamp(delta.x / 220.0, -1.0, 1.0)
		pitch_input = clamp(-delta.y / 220.0, -1.0, 1.0)

func _process(delta: float) -> void:
	if crashed:
		return
	speed = move_toward(speed, 245.0, 22.0 * delta)
	plane.rotate_z(deg_to_rad(-bank_input * 65.0) * delta)
	plane.rotate_x(deg_to_rad(pitch_input * 35.0) * delta)
	plane.position.z -= speed * delta * 0.16
	plane.position.y += pitch_input * speed * delta * 0.006
	plane.position.y = maxf(plane.position.y, 0.0)
	if plane.position.y < -0.5:
		_crash()
	var altitude := maxf(plane.position.y, 0.0) * 10.0
	hud.text = "KIX JET COMBAT  |  TRAINING\nSPD  %03d km/h    ALT  %04d m\nGEAR  %s    STATUS  %s" % [int(speed), int(altitude), "DOWN" if gear_down else "UP", "FLIGHT"]
	speed_bar.value = speed / 245.0 * 100.0
	drag_origin = get_viewport().get_mouse_position() if dragging and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) else drag_origin

func _toggle_gear() -> void:
	gear_down = not gear_down
	gear_button.text = "GEAR: DOWN" if gear_down else "GEAR: UP"

func _cycle_fov() -> void:
	fov_index = (fov_index + 1) % fov_values.size()
	camera.fov = fov_values[fov_index]
	settings_button.text = "FOV: %d" % int(camera.fov)

func _crash() -> void:
	crashed = true
	restart_button.visible = true
	hud.text = "AIRCRAFT CRASHED\nTap RESTART FLIGHT to return to runway."

func _restart() -> void:
	plane.position = Vector3.ZERO
	plane.rotation = Vector3.ZERO
	speed = 0.0
	pitch_input = 0.0
	bank_input = 0.0
	gear_down = true
	gear_button.text = "GEAR: DOWN"
	crashed = false
	restart_button.visible = false
