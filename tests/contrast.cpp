/* Every theme, season and mode keeps its text readable (WCAG AA): ink, muted,
   accent and red at least 4.5:1, faint at least 3:1, against the page and a card on it. */
#include "../src/theme.h"
#include <assert.h>
#include <stdio.h>
int main(){
 for(int t=0;t<THEME_COUNT;t++)for(int s=0;s<4;s++)for(int d=0;d<2;d++){
  Palette p=theme_palette(t,s,d);int card=layer_over(p.glass,p.paper);
  const int text[]={p.ink,p.muted,p.accent,p.red};
  for(int k=0;k<4;k++){
   if(contrast_ratio(text[k],p.paper)<4.5||contrast_ratio(text[k],card)<4.5){printf("theme %d season %d dark %d colour %d: %.2f %.2f\n",t,s,d,k,contrast_ratio(text[k],p.paper),contrast_ratio(text[k],card));return 1;}
  }
  assert(contrast_ratio(p.faint,p.paper)>=3&&contrast_ratio(p.faint,card)>=3);
  assert(contrast_ratio(p.onAccent,p.accent)>=4.5);
 }
 puts("contrast ok");return 0;
}
