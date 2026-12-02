extends Node3D

# KIX Jet Combat - mobile arcade flight and combat prototype.
const MAX_SPEED := 520.0
const ACCELERATION := 58.0
const GRAVITY := 9.81
const MIN_LANDING_SPEED := 145.0
const GROUND_Y := -1.45
const MAX_ALTITUDE := 2600.0
const LOCK_RANGE := 1450.0
const LOCK_CONE := 0.94

var plane: Node3D
var camera_pivot: Node3D
var camera: Camera3D
var aircraft_model: Node3D
var terrain: MeshInstance3D
var enemy: Node3D
var enemy_health := 100.0
var enemy_velocity := Vector3.ZERO
var enemy_fire_timer := 3.0
var enemy_respawn_timer := 0.0

var speed := 0.0
var throttle := 0.72
var vertical_velocity := 0.0
var gear_down := true
var crashed := false
var landed := false
var has_flown := false
var player_health := 100.0
var flare_timer := 0.0
var lock_progress := 0.0
var locked_target := false

var stick_value := Vector2.ZERO
var camera_drag_id := -1
var camera_last_position := Vector2.ZERO
var mouse_camera_drag := false
var camera_yaw := 0.0
var camera_pitch := deg_to_rad(-9.0)
var camera_distance := 34.0
var fov_values := [62.0, 74.0, 86.0]
var fov_index := 1

var hud: Label
var status_label: Label
var lock_label: Label
var health_bar: ProgressBar
var speed_bar: ProgressBar
var throttle_bar: ProgressBar
var joystick: TouchJoystick
var gear_button: Button
var view_button: Button
var restart_button: Button
var throttle_up_button: Button
var throttle_down_button: Button
var fire_button: Button
var flare_button: Button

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
		draw_circle(center, radius, Color(0.03, 0.07, 0.10, 0.64))
		draw_arc(center, radius, 0.0, TAU, 48, Color(0.55, 0.82, 0.95, 0.9), 3.0)
		draw_circle(center + value * radius * 0.72, radius * 0.31, Color(0.10, 0.48, 0.72, 0.96))
		draw_arc(center + value * radius * 0.72, radius * 0.31, 0.0, TAU, 36, Color(0.82, 0.95, 1.0), 2.0)

class GuidedMissile extends Node3D:
	signal struck(target: Node3D, damage: float, player_owned: bool)
	var target: Node3D
	var player_owned := true
	var velocity := Vector3.ZERO
	var life := 9.0
	var damage := 50.0
	var decoy_position := Vector3.ZERO
	var decoy_active := false

	func setup(target_node: Node3D, from_player: bool, start_velocity: Vector3) -> void:
		target = target_node
		player_owned = from_player
		velocity = start_velocity
		add_to_group("guided_missiles")
		var mesh_node := MeshInstance3D.new()
		var mesh := SphereMesh.new()
		mesh.radius = 0.48
		mesh.height = 1.3
		mesh_node.mesh = mesh
		var mat := StandardMaterial3D.new()
		mat.albedo_color = Color(0.9, 0.92, 0.82) if from_player else Color(1.0, 0.32, 0.12)
		mat.emission_enabled = true
		mat.emission = Color(1.0, 0.42, 0.08) if from_player else Color(1.0, 0.12, 0.03)
		mesh_node.material_override = mat
		add_child(mesh_node)

	func _physics_process(delta: float) -> void:
		life -= delta
		if life <= 0.0 or not is_instance_valid(target):
			queue_free()
			return
		var aim_point := decoy_position if decoy_active else target.global_position
		var direction := (aim_point - global_position).normalized()
		var missile_speed := 310.0 if player_owned else 265.0
		velocity = velocity.lerp(direction * missile_speed, minf(1.0, delta * 2.8))
		if velocity.length_squared() > 0.01:
			look_at(global_position + velocity.normalized(), Vector3.UP)
		global_position += velocity * delta
		if global_position.distance_to(aim_point) < 13.0:
			struck.emit(target, damage, player_owned)
			queue_free()

func _ready() -> void:
	_build_world()
	_build_aircraft()
	_spawn_enemy()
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
	env.ambient_light_energy = 0.85
	world.environment = env
	add_child(world)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-48, -25, 0)
	sun.light_energy = 1.25
	add_child(sun)

	# A large ground tile follows the aircraft, creating an endless green landscape.
	terrain = MeshInstance3D.new()
	terrain.name = "EndlessGreenTerrain"
	var terrain_mesh := PlaneMesh.new()
	terrain_mesh.size = Vector2(5200, 5200)
	terrain.mesh = terrain_mesh
	var terrain_mat := StandardMaterial3D.new()
	terrain_mat.albedo_color = Color(0.19, 0.43, 0.17)
	terrain_mat.roughness = 1.0
	terrain.material_override = terrain_mat
	terrain.position = Vector3(0, -2.0, 0)
	add_child(terrain)

	# Fixed airport runway and markings remain at the starting airfield.
	add_child(_make_box("Airport runway", Vector3(0, GROUND_Y, -220), Vector3(32, 0.12, 650), Color(0.105, 0.12, 0.13)))
	for z in range(90, -541, -35):
		add_child(_make_box("Runway centre marking", Vector3(0, GROUND_Y + 0.08, z), Vector3(0.65, 0.04, 17), Color(0.94, 0.94, 0.84)))
	for side in [-1, 1]:
		add_child(_make_box("Runway edge", Vector3(side * 14.5, GROUND_Y + 0.09, -220), Vector3(0.5, 0.04, 650), Color(0.9, 0.9, 0.8)))
	for i in range(16):
		var hill_x := -1050.0 + float(i) * 140.0
		var hill := _make_box("Horizon hill", Vector3(hill_x, 12.0, -1150.0), Vector3(110, 70 + float((i * 13) % 55), 140), Color(0.20, 0.36, 0.19))
		add_child(hill)

func _make_box(label_text: String, pos: Vector3, box_size: Vector3, color: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.name = label_text
	var box := BoxMesh.new()
	box.size = box_size
	node.mesh = box
	node.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 0.95
	node.material_override = mat
	return node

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
	else:
		push_error("F-16 model could not be loaded.")
		aircraft_model = Node3D.new()
		plane.add_child(aircraft_model)

	camera_pivot = Node3D.new()
	camera_pivot.name = "IndependentLookRig"
	plane.add_child(camera_pivot)
	camera = Camera3D.new()
	camera.name = "DistantChaseCamera"
	camera.position = Vector3(0, 7.5, camera_distance)
	camera.fov = fov_values[fov_index]
	camera_pivot.add_child(camera)
	camera.current = true

func _spawn_enemy() -> void:
	enemy = Node3D.new()
	enemy.name = "EnemyFighter"
	enemy.position = plane.global_position + Vector3(210, 155, -820)
	add_child(enemy)
	var body := MeshInstance3D.new()
	var body_mesh := BoxMesh.new()
	body_mesh.size = Vector3(3.0, 2.2, 15.0)
	body.mesh = body_mesh
	var body_mat := StandardMaterial3D.new()
	body_mat.albedo_color = Color(0.48, 0.19, 0.14)
	body_mat.metallic = 0.35
	body.material_override = body_mat
	enemy.add_child(body)
	var wings := MeshInstance3D.new()
	var wing_mesh := BoxMesh.new()
	wing_mesh.size = Vector3(17.0, 0.7, 4.0)
	wings.mesh = wing_mesh
	wings.position.z = -1.0
	wings.material_override = body_mat
	enemy.add_child(wings)
	enemy_health = 100.0
	enemy_fire_timer = 3.0
	enemy_velocity = Vector3(0, 0, 120)

func _build_hud() -> void:
	var layer := CanvasLayer.new()
	layer.name = "CombatHUD"
	add_child(layer)
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_PASS
	layer.add_child(root)

	var panel := PanelContainer.new()
	panel.position = Vector2(14, 12)
	panel.custom_minimum_size = Vector2(300, 142)
	root.add_child(panel)
	var column := VBoxContainer.new()
	panel.add_child(column)
	hud = Label.new()
	hud.text = "KIX JET COMBAT  |  F-16"
	hud.add_theme_font_size_override("font_size", 17)
	column.add_child(hud)
	speed_bar = ProgressBar.new()
	speed_bar.max_value = MAX_SPEED
	speed_bar.show_percentage = false
	speed_bar.custom_minimum_size = Vector2(270, 12)
	column.add_child(speed_bar)
	throttle_bar = ProgressBar.new()
	throttle_bar.max_value = 100
	throttle_bar.show_percentage = false
	throttle_bar.custom_minimum_size = Vector2(270, 10)
	column.add_child(throttle_bar)
	health_bar = ProgressBar.new()
	health_bar.max_value = 100
	health_bar.value = 100
	health_bar.show_percentage = false
	health_bar.custom_minimum_size = Vector2(270, 10)
	column.add_child(health_bar)
	lock_label = Label.new()
	lock_label.text = "TARGET: SEARCHING"
	column.add_child(lock_label)
	status_label = Label.new()
	status_label.text = "LEFT: FLY  |  RIGHT: LOOK"
	status_label.add_theme_font_size_override("font_size", 12)
	column.add_child(status_label)

	joystick = TouchJoystick.new()
	joystick.name = "FlightStick"
	joystick.position = Vector2(22, -194)
	joystick.size = Vector2(174, 174)
	joystick.anchor_top = 1.0
	joystick.anchor_bottom = 1.0
	joystick.changed.connect(_on_joystick_changed)
	root.add_child(joystick)

	throttle_up_button = _add_button(root, "THROTTLE +", Vector2(-170, -252), Vector2(154, 48))
	throttle_down_button = _add_button(root, "THROTTLE -", Vector2(-170, -198), Vector2(154, 48))
	gear_button = _add_button(root, "GEAR: DOWN", Vector2(-170, -144), Vector2(154, 48))
	view_button = _add_button(root, "CAMERA VIEW", Vector2(-170, -90), Vector2(154, 48))
	restart_button = _add_button(root, "RESTART", Vector2(-170, -306), Vector2(154, 48))
	fire_button = _add_button(root, "FIRE MISSILE", Vector2(-340, -252), Vector2(154, 48))
	flare_button = _add_button(root, "FLARES", Vector2(-340, -198), Vector2(154, 48))
	restart_button.visible = false

	throttle_up_button.button_down.connect(func(): throttle = minf(1.0, throttle + 0.12))
	throttle_down_button.button_down.connect(func(): throttle = maxf(0.0, throttle - 0.12))
	gear_button.pressed.connect(_toggle_gear)
	view_button.pressed.connect(_cycle_camera)
	restart_button.pressed.connect(_restart)
	fire_button.pressed.connect(_fire_player_missile)
	flare_button.pressed.connect(_deploy_flares)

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
	button.add_theme_font_size_override("font_size", 14)
	parent.add_child(button)
	return button

func _on_joystick_changed(value: Vector2) -> void:
	stick_value = value

func _input(event: InputEvent) -> void:
	if crashed or landed:
		return
	var viewport_size := get_viewport().get_visible_rect().size
	if event is InputEventScreenTouch:
		if event.pressed and event.position.x > viewport_size.x * 0.48 and event.position.y < viewport_size.y - 320.0:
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
	camera_yaw = wrapf(camera_yaw - delta.x * 0.0055, -PI, PI)
	camera_pitch = clampf(camera_pitch - delta.y * 0.0038, deg_to_rad(-48.0), deg_to_rad(18.0))
	_update_camera_transform()

func _update_camera_transform() -> void:
	if not is_instance_valid(camera_pivot):
		return
	camera_pivot.rotation = Vector3(camera_pitch, camera_yaw, 0.0)
	camera.position = Vector3(0, 7.5, camera_distance)

func _physics_process(delta: float) -> void:
	if crashed or landed:
		return
	# Follow the aircraft with the terrain tile so the green world has no visible edge.
	terrain.global_position.x = plane.global_position.x
	terrain.global_position.z = plane.global_position.z
	_update_flight(delta)
	_update_enemy(delta)
	_update_lock(delta)
	_update_missiles(delta)
	_update_hud()

func _update_flight(delta: float) -> void:
	var pitch_command := -stick_value.y
	var roll_command := stick_value.x
	plane.rotation.x = clampf(plane.rotation.x + pitch_command * 0.68 * delta, deg_to_rad(-42.0), deg_to_rad(42.0))
	var target_bank := -roll_command * deg_to_rad(62.0)
	plane.rotation.z = lerp_angle(plane.rotation.z, target_bank, minf(1.0, delta * 2.8))
	plane.rotation.y += -sin(plane.rotation.z) * 0.72 * delta

	var target_speed := throttle * MAX_SPEED
	speed = move_toward(speed, target_speed, ACCELERATION * delta)
	var drag := 0.0025 * speed * speed / MAX_SPEED
	speed = maxf(0.0, speed - drag * delta)
	var forward := -plane.global_basis.z.normalized()
	var speed_factor := speed / 190.0
	var lift := clampf(speed_factor * speed_factor, 0.0, 2.2) * GRAVITY
	var aoa_factor := clampf(1.0 + plane.rotation.x * 0.75, 0.35, 1.35)
	lift *= aoa_factor
	if speed < 105.0:
		lift *= clampf(speed / 105.0, 0.25, 1.0)
	vertical_velocity += (lift - GRAVITY) * delta
	vertical_velocity = clampf(vertical_velocity, -65.0, 65.0)
	plane.global_position += forward * speed * delta
	plane.global_position.y += vertical_velocity * delta
	if plane.global_position.y > MAX_ALTITUDE:
		plane.global_position.y = MAX_ALTITUDE
		vertical_velocity = minf(vertical_velocity, 0.0)
	_check_ground_contact()

func _update_enemy(delta: float) -> void:
	if not is_instance_valid(enemy):
		enemy_respawn_timer -= delta
		if enemy_respawn_timer <= 0.0:
			_spawn_enemy()
		return
	var forward := -plane.global_basis.z.normalized()
	var side := plane.global_basis.x.normalized()
	var desired_position := plane.global_position + forward * 720.0 + Vector3.UP * 145.0 + side * 180.0
	var to_desired := desired_position - enemy.global_position
	var desired_velocity := to_desired.normalized() * 205.0
	enemy_velocity = enemy_velocity.lerp(desired_velocity, minf(1.0, delta * 0.32))
	enemy.global_position += enemy_velocity * delta
	if enemy_velocity.length_squared() > 1.0:
		enemy.look_at(enemy.global_position + enemy_velocity, Vector3.UP)
	enemy_fire_timer -= delta
	var distance := enemy.global_position.distance_to(plane.global_position)
	if enemy_fire_timer <= 0.0 and distance < 1050.0 and distance > 180.0:
		_fire_enemy_missile()
		enemy_fire_timer = 5.5

func _update_lock(delta: float) -> void:
	if not is_instance_valid(enemy):
		locked_target = false
		lock_progress = 0.0
		return
	var direction := (enemy.global_position - plane.global_position).normalized()
	var forward := -plane.global_basis.z.normalized()
	var distance := plane.global_position.distance_to(enemy.global_position)
	var in_cone := forward.dot(direction) > LOCK_CONE
	if distance < LOCK_RANGE and in_cone:
		lock_progress = minf(1.5, lock_progress + delta)
	else:
		lock_progress = maxf(0.0, lock_progress - delta * 1.5)
	locked_target = lock_progress >= 1.5

func _fire_player_missile() -> void:
	if not locked_target or not is_instance_valid(enemy) or crashed or landed:
		status_label.text = "MISSILE: GET A TARGET LOCK"
		return
	var missile := GuidedMissile.new()
	add_child(missile)
	missile.global_position = plane.global_position + (-plane.global_basis.z * 9.0) + Vector3.UP * 1.0
	missile.setup(enemy, true, -plane.global_basis.z * maxf(speed, 180.0))
	missile.struck.connect(_on_missile_struck)
	lock_progress = 0.0
	locked_target = false
	status_label.text = "FOX TWO! MISSILE AWAY"

func _fire_enemy_missile() -> void:
	if flare_timer > 0.0:
		return
	var missile := GuidedMissile.new()
	add_child(missile)
	missile.global_position = enemy.global_position + (-enemy.global_basis.z * 8.0)
	missile.setup(plane, false, -enemy.global_basis.z * 190.0)
	missile.struck.connect(_on_missile_struck)

func _on_missile_struck(target: Node3D, damage: float, player_owned: bool) -> void:
	if player_owned and target == enemy:
		enemy_health -= damage
		if enemy_health <= 0.0:
			enemy.queue_free()
			enemy = null
			enemy_respawn_timer = 8.0
			status_label.text = "ENEMY DESTROYED"
	else:
		player_health = maxf(0.0, player_health - damage)
		if player_health <= 0.0:
			_crash("AIRCRAFT DESTROYED")

func _update_missiles(_delta: float) -> void:
	if flare_timer > 0.0:
		flare_timer = maxf(0.0, flare_timer - _delta)

func _deploy_flares() -> void:
	flare_timer = 3.0
	for item in get_tree().get_nodes_in_group("guided_missiles"):
		if item is GuidedMissile and not item.player_owned:
			item.decoy_active = true
			item.decoy_position = plane.global_position + Vector3(0, -18, 28)
	status_label.text = "FLARES RELEASED"

func _check_ground_contact() -> void:
	if plane.global_position.y > 0.35:
		if speed > 155.0:
			has_flown = true
		return
	var x_ok := absf(plane.global_position.x) < 13.0
	var z_ok := plane.global_position.z < 105.0 and plane.global_position.z > -545.0
	var on_runway := x_ok and z_ok
	if not has_flown and on_runway and gear_down:
		plane.global_position.y = 0.35
		if speed >= 185.0 and plane.rotation.x > 0.10:
			has_flown = true
			vertical_velocity = maxf(vertical_velocity, 2.0)
		else:
			vertical_velocity = 0.0
		return
	if has_flown and on_runway and gear_down and speed <= MIN_LANDING_SPEED and absf(plane.rotation.x) < 0.18 and absf(plane.rotation.z) < 0.18:
		landed = true
		plane.global_position.y = 0.35
		speed = 0.0
		throttle = 0.0
		restart_button.visible = true
		status_label.text = "LANDED SAFELY"
	elif not on_runway:
		_crash("GROUND IMPACT")
	else:
		plane.global_position.y = 0.35
		vertical_velocity = 0.0

func _update_hud() -> void:
	var altitude := maxf(0.0, plane.global_position.y - 0.35) * 10.0
	hud.text = "KIX JET COMBAT  |  F-16\nSPD %03d km/h   ALT %04d m" % [int(speed), int(altitude)]
	speed_bar.value = speed\n\tthrottle_bar.value = throttle * 100.0
	health_bar.value = player_health
	var lock_text := "TARGET: NO CONTACT"
	if is_instance_valid(enemy):
		var distance := int(plane.global_position.distance_to(enemy.global_position))
		lock_text = "LOCKED  |  %dm" % distance if locked_target else "LOCKING %d%%  |  %dm" % [int(lock_progress / 1.5 * 100.0), distance]
	lock_label.text = lock_text
	fire_button.disabled = not locked_target
	if flare_timer > 0.0:
		flare_button.text = "FLARES %.1f" % flare_timer
	else:
		flare_button.text = "FLARES"
	if not crashed and not landed and not status_label.text.begins_with("FOX") and not status_label.text.begins_with("ENEMY"):
		status_label.text = "THR %d%%  |  GEAR %s  |  ENEMY HP %d" % [int(throttle * 100.0), "DOWN" if gear_down else "UP", int(enemy_health)]

func _toggle_gear() -> void:
	gear_down = not gear_down
	gear_button.text = "GEAR: DOWN" if gear_down else "GEAR: UP"

func _cycle_camera() -> void:
	fov_index = (fov_index + 1) % fov_values.size()
	camera.fov = fov_values[fov_index]
	camera_distance = 34.0 if camera_distance < 40.0 else 48.0
	camera_yaw = 0.0
	camera_pitch = deg_to_rad(-9.0)
	_update_camera_transform()
	view_button.text = "CAM %dm" % int(camera_distance)

func _crash(reason: String) -> void:
	crashed = true
	restart_button.visible = true
	status_label.text = reason + "  |  RESTART"

func _restart() -> void:
	for item in get_tree().get_nodes_in_group("guided_missiles"):
		item.queue_free()
	if is_instance_valid(enemy):
		enemy.queue_free()
	enemy = null
	plane.position = Vector3(0, 0.35, 0)
	plane.rotation = Vector3.ZERO
	speed = 0.0
	throttle = 0.72
	vertical_velocity = 0.0
	stick_value = Vector2.ZERO
	gear_down = true
	landed = false
	has_flown = false
	crashed = false
	player_health = 100.0
	flare_timer = 0.0
	lock_progress = 0.0
	locked_target = false
	enemy_respawn_timer = 0.0
	camera_yaw = 0.0
	camera_pitch = deg_to_rad(-9.0)
	camera_distance = 34.0
	gear_button.text = "GEAR: DOWN"
	view_button.text = "CAMERA VIEW"
	restart_button.visible = false
	_spawn_enemy()
	_update_camera_transform()
	_update_hud()
