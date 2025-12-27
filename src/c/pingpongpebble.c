#include <pebble.h>

// ===== Enums and Typedefs =====
typedef enum {
  SCREEN_GAME_SELECTION,
  SCREEN_SERVICE_SELECTION,
  SCREEN_MAIN_GAME,
  SCREEN_MATCH_WIN,
  SCREEN_MATCH_OVER
} ScreenType;

typedef enum {
  SERVICE_PLAYER,
  SERVICE_OPPONENT
} ServiceType;

// ===== Game State Structure =====
typedef struct {
  uint8_t opponent_games_won;
  uint8_t player_games_won;
  uint8_t total_games;
  
  uint8_t opponent_score;
  uint8_t player_score;
  ServiceType current_service;
  
  ScreenType current_screen;
  
  uint8_t selected_game_count;
} GameState;

static GameState s_game_state = {0};
static Window *s_window = NULL;

// ===== Forward Declarations =====
static void show_game_selection_screen(void);
static void show_service_selection_screen(void);
static void show_main_game_screen(void);
static void show_match_win_screen(void);
static void show_match_over_screen(void);

// ===== Utility Functions =====
static bool is_game_won(uint8_t player_score, uint8_t opponent_score) {
  // Need 11 points with 2-point margin
  if (player_score >= 11 && player_score - opponent_score >= 2) {
    return true;
  }
  return false;
}

static bool is_deuce(uint8_t player_score, uint8_t opponent_score) {
  return player_score == opponent_score && player_score >= 1;
}

// ===== Game Selection Screen =====
static TextLayer *s_game_selection_label;
static TextLayer *s_game_selection_value;
static TextLayer *s_game_selection_help;
static char s_game_selection_buffer[8];

static void update_game_selection_display(void) {
  snprintf(s_game_selection_buffer, sizeof(s_game_selection_buffer), "%u", s_game_state.selected_game_count);
  text_layer_set_text(s_game_selection_value, s_game_selection_buffer);
}

static void game_selection_up_click(ClickRecognizerRef recognizer, void *context) {
  if (s_game_state.selected_game_count < 9) {
    s_game_state.selected_game_count = (s_game_state.selected_game_count == 0) ? 1 : 
                                       (s_game_state.selected_game_count + 2);
    update_game_selection_display();
  }
}

static void game_selection_down_click(ClickRecognizerRef recognizer, void *context) {
  if (s_game_state.selected_game_count > 1) {
    s_game_state.selected_game_count -= 2;
    update_game_selection_display();
  }
}

static void game_selection_select_click(ClickRecognizerRef recognizer, void *context) {
  s_game_state.total_games = s_game_state.selected_game_count;
  show_service_selection_screen();
}

static void game_selection_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, game_selection_up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, game_selection_down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, game_selection_select_click);
}

static void game_selection_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  s_game_selection_label = text_layer_create(GRect(0, 20, bounds.size.w, 40));
  text_layer_set_text(s_game_selection_label, "Games in Match?");
  text_layer_set_text_alignment(s_game_selection_label, GTextAlignmentCenter);
  text_layer_set_font(s_game_selection_label, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_game_selection_label, GColorClear);
  text_layer_set_text_color(s_game_selection_label, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_game_selection_label));
  
  s_game_selection_value = text_layer_create(GRect(0, 60, bounds.size.w, 50));
  text_layer_set_text_alignment(s_game_selection_value, GTextAlignmentCenter);
  text_layer_set_font(s_game_selection_value, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
  text_layer_set_background_color(s_game_selection_value, GColorClear);
  text_layer_set_text_color(s_game_selection_value, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_game_selection_value));
  
  s_game_selection_help = text_layer_create(GRect(0, 120, bounds.size.w, 28));
  text_layer_set_text(s_game_selection_help, "Up/Down to scroll\nSelect to confirm");
  text_layer_set_text_alignment(s_game_selection_help, GTextAlignmentCenter);
  text_layer_set_font(s_game_selection_help, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_background_color(s_game_selection_help, GColorClear);
  text_layer_set_text_color(s_game_selection_help, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_game_selection_help));
  
  s_game_state.selected_game_count = 1;
  update_game_selection_display();
}

static void game_selection_window_unload(Window *window) {
  text_layer_destroy(s_game_selection_label);
  text_layer_destroy(s_game_selection_value);
  text_layer_destroy(s_game_selection_help);
}

static void show_game_selection_screen(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
  
  s_window = window_create();
  window_set_click_config_provider(s_window, game_selection_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = game_selection_window_load,
    .unload = game_selection_window_unload,
  });
  window_stack_push(s_window, true);
}

// ===== Service Selection Screen =====
static TextLayer *s_service_label;
static TextLayer *s_service_instructions;
static TextLayer *s_service_value;
static AppTimer *s_service_timer = NULL;

static void service_timer_callback(void *context) {
  s_service_timer = NULL;
  show_main_game_screen();
}

static void service_up_click(ClickRecognizerRef recognizer, void *context) {
  if (s_service_timer) {
    app_timer_cancel(s_service_timer);
    s_service_timer = NULL;
  }
  s_game_state.current_service = SERVICE_OPPONENT;
  show_main_game_screen();
}

static void service_down_click(ClickRecognizerRef recognizer, void *context) {
  if (s_service_timer) {
    app_timer_cancel(s_service_timer);
    s_service_timer = NULL;
  }
  s_game_state.current_service = SERVICE_PLAYER;
  show_main_game_screen();
}

static void service_select_click(ClickRecognizerRef recognizer, void *context) {
  // Create result layer only when random is selected
  Layer *window_layer = window_get_root_layer(s_window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Destroy instructions layer
  if (s_service_instructions) {
    text_layer_destroy(s_service_instructions);
    s_service_instructions = NULL;
  }
  
  // Create result layer
  s_service_value = text_layer_create(GRect(0, 75, bounds.size.w, 50));
  text_layer_set_text_alignment(s_service_value, GTextAlignmentCenter);
  text_layer_set_font(s_service_value, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
  text_layer_set_background_color(s_service_value, GColorClear);
  text_layer_set_text_color(s_service_value, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_service_value));
  
  // Randomly select service
  uint32_t rand_val = rand() % 2;
  if (rand_val == 0) {
    s_game_state.current_service = SERVICE_PLAYER;
    text_layer_set_text(s_service_value, "You");
  } else {
    s_game_state.current_service = SERVICE_OPPONENT;
    text_layer_set_text(s_service_value, "Opp");
  }
  
  // Schedule transition after 3 seconds
  s_service_timer = app_timer_register(3000, service_timer_callback, NULL);
}

static void service_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, service_up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, service_down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, service_select_click);
}

static void service_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  s_service_label = text_layer_create(GRect(5, 30, bounds.size.w - 10, 40));
  text_layer_set_text(s_service_label, "Who serves first?");
  text_layer_set_text_alignment(s_service_label, GTextAlignmentCenter);
  text_layer_set_font(s_service_label, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_service_label, GColorClear);
  text_layer_set_text_color(s_service_label, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_service_label));
  
  s_service_instructions = text_layer_create(GRect(5, 75, bounds.size.w - 10, 50));
  text_layer_set_text(s_service_instructions, "Up: Opponent\nCtr: Random\nDwn: You");
  text_layer_set_text_alignment(s_service_instructions, GTextAlignmentCenter);
  text_layer_set_font(s_service_instructions, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_background_color(s_service_instructions, GColorClear);
  text_layer_set_text_color(s_service_instructions, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_service_instructions));
  
  s_service_value = NULL;
}

static void service_window_unload(Window *window) {
  if (s_service_timer) {
    app_timer_cancel(s_service_timer);
    s_service_timer = NULL;
  }
  text_layer_destroy(s_service_label);
  if (s_service_instructions) {
    text_layer_destroy(s_service_instructions);
    s_service_instructions = NULL;
  }
  if (s_service_value) {
    text_layer_destroy(s_service_value);
    s_service_value = NULL;
  }
}

static void show_service_selection_screen(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
  
  s_window = window_create();
  window_set_click_config_provider(s_window, service_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = service_window_load,
    .unload = service_window_unload,
  });
  window_stack_push(s_window, true);
}

// ===== Main Game Screen =====
static Layer *s_game_layer;
static TextLayer *s_debug_layer;
static char s_debug_buffer[64];

static void game_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  
  // Draw net line (center horizontal line)
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_line(ctx, GPoint(2, bounds.size.h / 2), 
                     GPoint(bounds.size.w - 2, bounds.size.h / 2));
  
  // (no centered DEUCE overlay anymore; deuce will be shown in the player's area)
  
  // Draw service indicator (filled circle) - left side
  int service_x = 15;
  if (s_game_state.current_service == SERVICE_OPPONENT) {
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_circle(ctx, GPoint(service_x, 15), 4);
  } else {
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_circle(ctx, GPoint(service_x, bounds.size.h - 15), 4);
  }
  
  // Ensure tallies are drawn in black
  graphics_context_set_text_color(ctx, GColorBlack);
  // Draw game tally - opponent (top right, showing X of Y)
  char opp_games[16];
  snprintf(opp_games, sizeof(opp_games), "%u of %u", s_game_state.opponent_games_won, s_game_state.total_games);
  graphics_draw_text(ctx, opp_games, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(bounds.size.w - 50, 5, 45, 20),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  
  // Draw game tally - player (bottom right, showing X of Y)
  char pl_games[16];
  snprintf(pl_games, sizeof(pl_games), "%u of %u", s_game_state.player_games_won, s_game_state.total_games);
  graphics_draw_text(ctx, pl_games, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(bounds.size.w - 50, bounds.size.h - 25, 45, 20),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);

  // Draw the large numeric scores (top and bottom).
  char opp_text[16];
  char pl_text[16];
  // Determine display strings for deuce/ace/normal
  if (is_deuce(s_game_state.player_score, s_game_state.opponent_score)) {
    // At deuce, top shows numeric, bottom shows "DEUCE"
    snprintf(opp_text, sizeof(opp_text), "%u", s_game_state.opponent_score);
    strcpy(pl_text, "DEUCE");
  } else if (s_game_state.player_score >= 10 && s_game_state.opponent_score >= 10) {
    // Show Ace for the leader regardless of current service
    if (s_game_state.player_score > s_game_state.opponent_score) {
      strcpy(pl_text, "Ace");
      snprintf(opp_text, sizeof(opp_text), "%u", s_game_state.opponent_score);
    } else {
      strcpy(opp_text, "Ace");
      snprintf(pl_text, sizeof(pl_text), "%u", s_game_state.player_score);
    }
  } else {
    snprintf(opp_text, sizeof(opp_text), "%u", s_game_state.opponent_score);
    snprintf(pl_text, sizeof(pl_text), "%u", s_game_state.player_score);
  }

  graphics_context_set_text_color(ctx, GColorBlack);
  // Top numeric / opponent
  graphics_draw_text(ctx, opp_text, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD),
                     GRect(0, 25, bounds.size.w, 56), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);

  // Bottom: if deuce, draw smaller BITHAM text at same position as numeric, otherwise draw big numeric/Ace
  if (strstr(pl_text, "DEUCE") != NULL) {
    GFont deuce_font = fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK);
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, pl_text, deuce_font,
                       GRect(0, bounds.size.h - 76, bounds.size.w, 56),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  } else {
    graphics_draw_text(ctx, pl_text, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD),
                       GRect(0, bounds.size.h - 76, bounds.size.w, 56),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
}


static void update_game_display(void) {
  layer_mark_dirty(s_game_layer);
}

// Update debug overlay with current numeric state
static void update_debug_display(void) {
  const char *svc = (s_game_state.current_service == SERVICE_PLAYER) ? "You" : "Opp";
  snprintf(s_debug_buffer, sizeof(s_debug_buffer), "P:%u O:%u S:%s G:%u",
           s_game_state.player_score, s_game_state.opponent_score,
           svc, s_game_state.total_games);
  if (s_debug_layer) {
    text_layer_set_text(s_debug_layer, s_debug_buffer);
  }
}

static void check_game_win(void) {
  if (is_game_won(s_game_state.player_score, s_game_state.opponent_score)) {
    s_game_state.player_games_won++;
    s_game_state.opponent_score = 0;
    s_game_state.player_score = 0;
    s_game_state.current_service = SERVICE_OPPONENT; // Loser serves next game
    update_game_display();
    
    // Check if match is won
    uint8_t wins_needed = (s_game_state.total_games / 2) + 1;
    if (s_game_state.player_games_won >= wins_needed) {
      show_match_win_screen();
      return;
    }
    
    // Check if match is over
    if (s_game_state.player_games_won + s_game_state.opponent_games_won >= s_game_state.total_games) {
      show_match_over_screen();
      return;
    }
  } else if (is_game_won(s_game_state.opponent_score, s_game_state.player_score)) {
    s_game_state.opponent_games_won++;
    s_game_state.opponent_score = 0;
    s_game_state.player_score = 0;
    s_game_state.current_service = SERVICE_PLAYER; // Loser serves next game
    update_game_display();
    
    // Check if match is won
    uint8_t wins_needed = (s_game_state.total_games / 2) + 1;
    if (s_game_state.opponent_games_won >= wins_needed) {
      show_match_win_screen();
      return;
    }
    
    // Check if match is over
    if (s_game_state.player_games_won + s_game_state.opponent_games_won >= s_game_state.total_games) {
      show_match_over_screen();
      return;
    }
  }
}

static void game_up_click(ClickRecognizerRef recognizer, void *context) {
  // Opponent's action
  if (s_game_state.current_service == SERVICE_OPPONENT) {
    // Opponent serves and scores
    // Check for Ace-to-Deuce reversion: if player had Ace and opponent now scores
    if (s_game_state.player_score == 11 && s_game_state.opponent_score == 10) {
      // Revert to deuce
      s_game_state.player_score = 10;
      s_game_state.opponent_score = 10;
    } else {
      s_game_state.opponent_score++;
    }
    update_game_display();
    check_game_win();
  } else {
    // Opponent doesn't have service, loses volley and gets it
    s_game_state.current_service = SERVICE_OPPONENT;
    layer_mark_dirty(s_game_layer);
  }
}

static void game_down_click(ClickRecognizerRef recognizer, void *context) {
  // Player's action
  if (s_game_state.current_service == SERVICE_PLAYER) {
    // Player serves and scores
    // Check for Ace-to-Deuce reversion: if opponent had Ace and player now scores
    if (s_game_state.opponent_score == 11 && s_game_state.player_score == 10) {
      // Revert to deuce
      s_game_state.opponent_score = 10;
      s_game_state.player_score = 10;
    } else {
      s_game_state.player_score++;
    }
    update_game_display();
    check_game_win();
  } else {
    // Player doesn't have service, loses volley and gets it
    s_game_state.current_service = SERVICE_PLAYER;
    layer_mark_dirty(s_game_layer);
  }
}

static void game_select_click(ClickRecognizerRef recognizer, void *context) {
  // Toggle service
  s_game_state.current_service = (s_game_state.current_service == SERVICE_PLAYER) ? 
                                  SERVICE_OPPONENT : SERVICE_PLAYER;
  layer_mark_dirty(s_game_layer);
}

static void game_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, game_up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, game_down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, game_select_click);
}

static void game_window_load(Window *window) {
  window_set_background_color(window, GColorWhite);

  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  // Create drawing layer for net and service indicator
  s_game_layer = layer_create(bounds);
  layer_set_update_proc(s_game_layer, game_layer_update_proc);
  layer_add_child(window_layer, s_game_layer);
  
  // Ensure display reflects current (zero) scores immediately
  update_game_display();

  // Debug layer (shows numeric state for troubleshooting)
  s_debug_layer = text_layer_create(GRect(6, (bounds.size.h/2) - 10, bounds.size.w - 12, 20));
  text_layer_set_font(s_debug_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_debug_layer, GTextAlignmentLeft);
  text_layer_set_background_color(s_debug_layer, GColorClear);
  text_layer_set_text_color(s_debug_layer, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_debug_layer));
}

static void game_window_unload(Window *window) {
  layer_destroy(s_game_layer);
  if (s_debug_layer) {
    text_layer_destroy(s_debug_layer);
    s_debug_layer = NULL;
  }
}

static void show_main_game_screen(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
  
  s_window = window_create();
  window_set_click_config_provider(s_window, game_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = game_window_load,
    .unload = game_window_unload,
  });
  window_stack_push(s_window, true);
  
  update_game_display();
  // update_debug_display();
}

// ===== Match Win Screen =====
static TextLayer *s_match_win_label;
static TextLayer *s_match_win_value;
static AppTimer *s_match_win_timer = NULL;

typedef struct {
  bool new_game;
  bool continue_match;
  bool end_game;
} MatchWinContext;

static void match_win_timer_callback(void *context) {
  s_match_win_timer = NULL;
}

static void match_win_up_click(ClickRecognizerRef recognizer, void *context) {
  // New game
  if (s_match_win_timer) {
    app_timer_cancel(s_match_win_timer);
    s_match_win_timer = NULL;
  }
  s_game_state.opponent_games_won = 0;
  s_game_state.player_games_won = 0;
  s_game_state.opponent_score = 0;
  s_game_state.player_score = 0;
  show_game_selection_screen();
}

static void match_win_select_click(ClickRecognizerRef recognizer, void *context) {
  // Continue this match
  if (s_match_win_timer) {
    app_timer_cancel(s_match_win_timer);
    s_match_win_timer = NULL;
  }
  s_game_state.opponent_score = 0;
  s_game_state.player_score = 0;
  show_main_game_screen();
}

static void match_win_down_click(ClickRecognizerRef recognizer, void *context) {
  // End game - close app
  if (s_match_win_timer) {
    app_timer_cancel(s_match_win_timer);
    s_match_win_timer = NULL;
  }
  window_stack_pop_all(true);
}

static void match_win_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, match_win_up_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, match_win_select_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, match_win_down_click);
}

static void match_win_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  const char *winner = (s_game_state.player_games_won > s_game_state.opponent_games_won) ? 
                       "You won!" : "Opponent won!";
  
  s_match_win_label = text_layer_create(GRect(5, 20, bounds.size.w - 10, 50));
  text_layer_set_text(s_match_win_label, winner);
  text_layer_set_text_alignment(s_match_win_label, GTextAlignmentCenter);
  text_layer_set_font(s_match_win_label, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_match_win_label, GColorClear);
  text_layer_set_text_color(s_match_win_label, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_match_win_label));
  
  s_match_win_value = text_layer_create(GRect(5, 75, bounds.size.w - 10, 50));
  text_layer_set_text(s_match_win_value, "Up: New\nSel: Continue\nDwn: End");
  text_layer_set_text_alignment(s_match_win_value, GTextAlignmentCenter);
  text_layer_set_font(s_match_win_value, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_background_color(s_match_win_value, GColorClear);
  text_layer_set_text_color(s_match_win_value, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_match_win_value));
  
  s_match_win_timer = app_timer_register(3000, match_win_timer_callback, NULL);
}

static void match_win_window_unload(Window *window) {
  if (s_match_win_timer) {
    app_timer_cancel(s_match_win_timer);
    s_match_win_timer = NULL;
  }
  text_layer_destroy(s_match_win_label);
  text_layer_destroy(s_match_win_value);
}

static void show_match_win_screen(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
  
  s_window = window_create();
  window_set_click_config_provider(s_window, match_win_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = match_win_window_load,
    .unload = match_win_window_unload,
  });
  window_stack_push(s_window, true);
}

// ===== Match Over Screen =====
static TextLayer *s_match_over_label;
static TextLayer *s_match_over_question;
static AppTimer *s_match_over_timer = NULL;

static void match_over_timer_callback(void *context) {
  s_match_over_timer = NULL;
}

static void match_over_up_click(ClickRecognizerRef recognizer, void *context) {
  // Play again
  if (s_match_over_timer) {
    app_timer_cancel(s_match_over_timer);
    s_match_over_timer = NULL;
  }
  s_game_state.opponent_games_won = 0;
  s_game_state.player_games_won = 0;
  s_game_state.opponent_score = 0;
  s_game_state.player_score = 0;
  show_game_selection_screen();
}

static void match_over_down_click(ClickRecognizerRef recognizer, void *context) {
  // End
  if (s_match_over_timer) {
    app_timer_cancel(s_match_over_timer);
    s_match_over_timer = NULL;
  }
  window_stack_pop_all(true);
}

static void match_over_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, match_over_up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, match_over_down_click);
}

static void match_over_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  
  const char *winner = (s_game_state.player_games_won > s_game_state.opponent_games_won) ? 
                       "You won!" : "Opponent won!";
  
  s_match_over_label = text_layer_create(GRect(5, 20, bounds.size.w - 10, 50));
  text_layer_set_text(s_match_over_label, winner);
  text_layer_set_text_alignment(s_match_over_label, GTextAlignmentCenter);
  text_layer_set_font(s_match_over_label, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_match_over_label, GColorClear);
  text_layer_set_text_color(s_match_over_label, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_match_over_label));
  
  s_match_over_question = text_layer_create(GRect(5, 75, bounds.size.w - 10, 50));
  text_layer_set_text(s_match_over_question, "Play again?\nUp: Yes\nDwn: No");
  text_layer_set_text_alignment(s_match_over_question, GTextAlignmentCenter);
  text_layer_set_font(s_match_over_question, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_background_color(s_match_over_question, GColorClear);
  text_layer_set_text_color(s_match_over_question, GColorBlack);
  layer_add_child(window_layer, text_layer_get_layer(s_match_over_question));
  
  s_match_over_timer = app_timer_register(2000, match_over_timer_callback, NULL);
}

static void match_over_window_unload(Window *window) {
  if (s_match_over_timer) {
    app_timer_cancel(s_match_over_timer);
    s_match_over_timer = NULL;
  }
  text_layer_destroy(s_match_over_label);
  text_layer_destroy(s_match_over_question);
}

static void show_match_over_screen(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
  
  s_window = window_create();
  window_set_click_config_provider(s_window, match_over_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = match_over_window_load,
    .unload = match_over_window_unload,
  });
  window_stack_push(s_window, true);
}

// ===== Main App =====
static void prv_init(void) {
  srand(time(NULL));
  show_game_selection_screen();
}

static void prv_deinit(void) {
  if (s_window) {
    window_destroy(s_window);
  }
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
