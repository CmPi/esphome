// Couronne-horloge (LVGL 9), dimensionnée sur min(largeur, hauteur).
#pragma once
#include <lvgl.h>
#include <cmath>
#include <cstdlib>

namespace horloge {

struct Trait {
  lv_obj_t *obj{nullptr};
  lv_point_precise_t p[2];
};

inline Trait reperes[12], t_heure, t_minute, t_seconde;
inline lv_obj_t *fond = nullptr;
inline bool pret = false;
inline int cx = 180, cy = 180;   // centre de l'écran
inline int taille = 360;         // min(largeur, hauteur)
inline int ouv = 100;            // 0 = invisible, 100 = en place
inline int lg = 52;              // largeur de la couronne (cote pour 360 px)
inline int der_h = 10, der_m = 10, der_s = 0;

using Source = void (*)(int &h, int &m, int &s);   // fournit l'heure
inline Source source = nullptr;
inline lv_timer_t *tic = nullptr;                  // en pause quand l'horloge est cachée

// Cote dessinée pour 360 px, ramenée à la taille réelle.
inline int px(int v360) { return (v360 * taille + 180) / 360; }

inline int largeur() { return px(lg); }
// Rayon dessiné pour une couronne de 52, adapté à la largeur courante.
inline int ray(int r52) { return px(180 - (180 - r52) * lg / 52); }
// Épaisseur de trait : suit la largeur, mais moins vite.
inline int trait(int v) { const int e = px(v * (lg + 26) / 78); return e < 1 ? 1 : e; }
inline int decalage() { return (100 - ouv) * largeur() / 100; }

// Trait radial entre les rayons r0 et r1 (0 degré = midi).
inline void placer(Trait &t, float degres, int r0, int r1) {
  const float a = degres * 3.14159265f / 180.0f;
  const float x0 = cx + r0 * sinf(a), y0 = cy - r0 * cosf(a);
  const float x1 = cx + r1 * sinf(a), y1 = cy - r1 * cosf(a);
  // L'objet n'occupe que le rectangle du trait : LVGL redessine peu.
  const int gx = (int) floorf(fminf(x0, x1)), gy = (int) floorf(fminf(y0, y1));
  t.p[0].x = (int) lroundf(x0) - gx;
  t.p[0].y = (int) lroundf(y0) - gy;
  t.p[1].x = (int) lroundf(x1) - gx;
  t.p[1].y = (int) lroundf(y1) - gy;
  lv_obj_set_pos(t.obj, gx, gy);
  lv_line_set_points(t.obj, t.p, 2);
}

inline void aiguilles() {
  const int d = decalage();
  placer(t_heure, (der_h % 12) * 30.0f + der_m * 0.5f, ray(137) + d, ray(157) + d);
  placer(t_minute, der_m * 6.0f + der_s * 0.1f, ray(137) + d, ray(171) + d);
  placer(t_seconde, der_s * 6.0f, ray(134) + d, ray(174) + d);
}

inline void afficher(lv_obj_t *o, bool visible) {
  if (visible) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

// Applique le degré d'ouverture : la couronne glisse vers l'extérieur.
inline void ouverture(int p) {
  if (!pret) return;
  ouv = p < 0 ? 0 : (p > 100 ? 100 : p);
  const bool visible = ouv > 0;
  const int d = decalage();
  lv_obj_set_style_border_width(fond, largeur() - d, 0);
  afficher(fond, visible);
  for (int i = 0; i < 12; i++) {
    afficher(reperes[i].obj, visible);
    lv_obj_set_style_line_width(reperes[i].obj, trait(i % 3 == 0 ? 5 : 3), 0);
    placer(reperes[i], i * 30.0f, ray(i % 3 == 0 ? 158 : 165) + d, ray(175) + d);
  }
  afficher(t_heure.obj, visible);
  afficher(t_minute.obj, visible);
  afficher(t_seconde.obj, visible);
  lv_obj_set_style_line_width(t_heure.obj, trait(14), 0);
  lv_obj_set_style_line_width(t_minute.obj, trait(9), 0);
  lv_obj_set_style_line_width(t_seconde.obj, trait(4), 0);
  aiguilles();
}

inline void creer_trait(lv_obj_t *parent, Trait &t, int epaisseur, uint32_t couleur) {
  t.obj = lv_line_create(parent);
  lv_obj_remove_style_all(t.obj);
  lv_obj_set_style_line_width(t.obj, epaisseur < 1 ? 1 : epaisseur, 0);
  lv_obj_set_style_line_color(t.obj, lv_color_hex(couleur), 0);
  lv_obj_set_style_line_rounded(t.obj, true, 0);
}

inline void lire() {
  if (source != nullptr) source(der_h, der_m, der_s);
}

inline void creer(lv_obj_t *parent, int w, int h, Source src, bool visible) {
  cx = w / 2;
  cy = h / 2;
  taille = w < h ? w : h;
  // Des objets dépassent de l'écran pendant la transition : pas de défilement.
  lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

  const int r = taille / 2;
  fond = lv_obj_create(parent);
  lv_obj_remove_style_all(fond);
  lv_obj_set_size(fond, 2 * r, 2 * r);
  lv_obj_set_pos(fond, cx - r, cy - r);
  lv_obj_set_style_radius(fond, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_color(fond, lv_color_hex(0x15171C), 0);
  lv_obj_set_style_border_opa(fond, LV_OPA_COVER, 0);
  lv_obj_remove_flag(fond, LV_OBJ_FLAG_CLICKABLE);

  for (int i = 0; i < 12; i++) {
    const bool quart = i % 3 == 0;
    creer_trait(parent, reperes[i], px(quart ? 5 : 3), quart ? 0xC8CCD4 : 0x6B707A);
  }
  creer_trait(parent, t_heure, px(14), 0xFFFFFF);
  creer_trait(parent, t_minute, px(9), 0x35C2FF);
  creer_trait(parent, t_seconde, px(4), 0xFF5A36);
  pret = true;
  source = src;
  lire();
  ouverture(visible ? 100 : 0);
  // Vérifie l'heure 5 fois par seconde ; ne redessine que si la seconde change.
  tic = lv_timer_create([](lv_timer_t *) {
    const int avant = der_s;
    lire();
    if (der_s != avant) aiguilles();
  }, 200, nullptr);
  if (!visible) lv_timer_pause(tic);
}

// Ouvre ou ferme la couronne. Peut être rappelé en pleine transition.
inline void montrer(bool visible, int duree_ms) {
  if (!pret) return;
  if (visible) {
    lire();
    lv_timer_resume(tic);
  }
  const int cible = visible ? 100 : 0;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, &ouv);   // relancer remplace l'animation en cours
  lv_anim_set_exec_cb(&a, [](void *, int32_t v) { ouverture(v); });
  lv_anim_set_values(&a, ouv, cible);
  lv_anim_set_duration(&a, duree_ms * abs(cible - ouv) / 100);
  lv_anim_set_completed_cb(&a, [](lv_anim_t *) {
    if (ouv == 0) lv_timer_pause(tic);
  });
  lv_anim_start(&a);
}

// Change la largeur de la couronne (cote pour 360 px), avec animation.
inline void epaisseur(int cible, int duree_ms) {
  if (!pret) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, &lg);
  lv_anim_set_exec_cb(&a, [](void *, int32_t v) {
    lg = v;
    ouverture(ouv);
  });
  lv_anim_set_values(&a, lg, cible);
  lv_anim_set_duration(&a, duree_ms);
  lv_anim_start(&a);
}

}  // namespace horloge