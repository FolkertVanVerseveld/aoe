#ifndef AOE_UI_H
#define AOE_UI_H 1

enum MenuState {
	kMenu_setup_init,
	kMenu_setup_start,
	kMenu_main_menu,
};

extern enum MenuState menu_state;

#endif