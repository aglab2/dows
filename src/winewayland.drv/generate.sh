gen() {
	wayland-scanner client-header ./$1.xml $1.h
	wayland-scanner private-code ./$1.xml $1.c
}

gen cursor-shape-v1
gen pointer-constraints-unstable-v1
gen pointer-warp-v1
gen relative-pointer-unstable-v1
gen text-input-unstable-v3
gen viewporter
gen wlr-data-control-unstable-v1
gen xdg-output-unstable-v1
gen xdg-shell
gen xdg-toplevel-icon-v1
gen alpha-modifier-v1
gen fractional-scale-v1
gen color-management-v1
