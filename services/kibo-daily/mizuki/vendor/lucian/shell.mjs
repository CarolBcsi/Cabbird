// Lucian UX/UI Prompt · Seokwoooo (MIT). Shared by Mizuki and report routes.
import {navigation} from './navigation.mjs';
export function shell(main,root,signal){
  navigation(main,root,signal);
  for(const image of main.querySelectorAll('img[data-optional-art]')){
    const hide=()=>image.remove();
    image.addEventListener('error',hide,{signal,once:true});
    if(image.complete&&!image.naturalWidth)hide();
  }
  for(const skill of main.querySelectorAll('a[data-show-skill]')){
    skill.addEventListener('click',event=>{
      if(event.ctrlKey||event.metaKey||event.shiftKey||event.altKey||event.button!==0)return;
      const lesson=document.getElementById(skill.hash.slice(1));
      if(lesson?.tagName!=='DETAILS'||!main.contains(lesson))return;
      lesson.open=true;
      lesson.querySelector('summary')?.focus({preventScroll:true});
    },{signal});
    const icon=skill.querySelector('img[data-skill-index]');
    if(!icon)continue;
    const noIcon=()=>icon.replaceWith(icon.dataset.skillIndex);
    icon.addEventListener('error',noIcon,{signal,once:true});
    if(icon.complete&&!icon.naturalWidth)noIcon();
  }
  for(const image of main.querySelectorAll('img[data-art-fallback]')){
    function rescue(){
      if(image.hasAttribute('data-art-fallback')){
        const local=image.dataset.artFallback;
        delete image.dataset.artFallback;
        if(image.getAttribute('src')!==local)image.src=local;
      }
    }
    image.addEventListener('error',rescue,{signal,once:true});
    if(image.complete&&!image.naturalWidth)rescue();
  }
}
