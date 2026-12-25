@archive HIGSBY_B
@size 255

script 45 mmbn4 {
	mugshotShow
		mugshot = Higsby
	msgOpen
	"""
	A normal order,or
	a * Wildcard order,
	huh?
	"""
	keyWait
		any = false
	clearMsg
	positionOptionVertical
		width = 8
	option
		brackets = false
		left = 0
		right = 0
		up = 2
		down = 1
	space
		count = 1
	"Normal order\n"
	positionOptionVertical
		width = 8
	option
		brackets = false
		left = 1
		right = 1
		up = 0
		down = 2
	space
		count = 1
	"Wildcard order\n"
	positionOptionVertical
		width = 8
	option
		brackets = false
		left = 2
		right = 2
		up = 1
		down = 0
	space
		count = 1
	"Cancel"
	select
		default = 0
		noDelay = false
		BSeparate = false
		disableB = false
		clear = true
		targets = [
			jump = 200,
			jump = 201,
			jump = 46,
			jump = continue
		]
}
script 200 mmbn4 {
	startShop
		shop = 16
}
script 201 mmbn4 {
	startShop
		shop = 17
}
