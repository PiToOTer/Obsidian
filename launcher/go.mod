module obsidian-launcher

go 1.27.5

replace golang.org/x/image => ../gomod/image

replace golang.org/x/text => ../gomod/text

require (
	golang.org/x/image v0.0.0
	golang.org/x/sys v0.51.0
	golang.org/x/text v0.45.0
)

replace golang.org/x/sys => ../gomod/sys
