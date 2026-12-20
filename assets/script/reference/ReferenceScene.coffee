$ = require 'jquery'
q = require 'q'
three = require 'three'
Graphics = require '../Graphics'
Resources = require '../Resources'
StrokeMesh = require '../StrokeMesh'
StrokeMeshLayer = require '../StrokeMeshLayer'

module.exports = ->
	# No Game, physics, UI controllers or trackball controls in reference mode.
	resources = new Resources models: ['sphere'], textures: ['stroke1']
	scene =
		geometry: 'sphere'
		width: 1000
		height: 500
		devicePixelRatio: 1
		camera:
			position: [0, 0, 2]
			up: [0, 1, 0]
			target: [0, 0, 0]
			fov: 75
			near: 0.1
			far: 1000
		object:
			position: [0, 0, 0]
			quaternion: [0, 0, 0, 1]
			scale: [1, 1, 1]
		borderSize: 0.1
		depthProxyExpansion: 0.1
		ambient: 0
		fillLights: 'Graphics.setupLights: six white directions, intensity 0.01'
		keyLights: [[-30, 0, 2], [-12, -110, 2], [-50, 115, 2]]
		layer:
			nStrokes: 500
			strokeSize: 0.3
			strokeTexture: 'stroke1'
			objectTexture: null
			enableRotation: 1
			curveFactor: 1
			depthEpsilon: 0.6
			specularIntensity: 2
			specularPower: 4
			specularMin: 0
			specularFadeIn: 0
			colors: type: 'randomHSL', hue: 0, sat: 0.5, lum: 0.25
	api = window.__reference = ready: false
	api.initialize = (data) ->
		throw new Error 'Reference already initialized' if api.ready
		resources.promise().then ->
			if data?
				unless data.format == 'painterly-strokes' and data.version == 1
					throw new Error 'Unsupported stroke dataset format/version'
				unless JSON.stringify(data.scene) == JSON.stringify(scene)
					throw new Error 'Scene parameter mismatch'
				unless data.layers.length == 1
					throw new Error 'Expected exactly one layer'
				for key, value of scene.layer when key != 'colors'
					unless data.layers[0][key] == value
						throw new Error "Layer parameter mismatch: #{key}"
			graphics = new Graphics
			graphics.renderer.devicePixelRatio = 1
			graphics.restart()
			graphics.setAmbient new three.Color scene.ambient
			camera = graphics.camera()
			camera.fov = scene.camera.fov
			camera.near = scene.camera.near
			camera.far = scene.camera.far
			camera.position.set scene.camera.position...
			camera.up.set scene.camera.up...
			camera.lookAt new three.Vector3 scene.camera.target...
			for [lat, longitude, intensity] in scene.keyLights
				phi = lat * Math.PI / 180 + Math.PI / 2
				theta = longitude * Math.PI / 180
				graphics.addLight
					color: 0xffffff
					intensity: intensity
					pos: new three.Vector3 \
						-Math.cos(theta) * Math.sin(phi),
						-Math.sin(theta) * Math.sin(phi),
						-Math.cos(phi)
			layer =
				if data?
					StrokeMeshLayer.fromData data.layers[0], resources
				else
					opts = $.extend {}, scene.layer,
						geometry: resources.geometry 'sphere'
						strokeTexture: resources.texture 'stroke1'
					StrokeMeshLayer.of opts
			mesh = new StrokeMesh (resources.geometry 'sphere'),
				scene.borderSize, [layer]
			mesh.threeObject().position.set scene.object.position...
			mesh.threeObject().quaternion.set scene.object.quaternion...
			mesh.threeObject().scale.set scene.object.scale...
			mesh.addToGraphics graphics
			graphics.bindToDiv ($ '#glContainer').css width: 1000, height: 500
			layer.ready().then ->
				material = layer.strokeSystem().material
				unless material.uniforms.strokeSize.value == 150
					throw new Error 'Stroke size uniform not initialized'
				unless material.uniforms.depthTexture.value == graphics.depthTexture()
					throw new Error 'Depth texture not initialized'
				api.draw = -> graphics.draw()
				api.capture = ->
					graphics.draw()
					graphics.imageDataURL()
				api.exportData = ->
					format: 'painterly-strokes'
					version: 1
					coordinateSpace: 'three-object-space'
					scene: scene
					layers: [layer.exportData()]
				api.state = ->
					samplerCalls: StrokeMeshLayer.generatedLayers
					strokeCount: layer.nStrokes()
					strokeSizePixels: material.uniforms.strokeSize.value
					depthTarget: [graphics.depthTexture().width,
						graphics.depthTexture().height]
					camera: camera.position.toArray()
					objectPosition: mesh.threeObject().position.toArray()
				graphics.draw()
				if graphics.renderer.getContext().getError() != 0
					throw new Error 'WebGL error during reference initialization'
				api.ready = true
				api.state()
