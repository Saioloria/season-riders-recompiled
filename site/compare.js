for (const box of document.querySelectorAll('.compare')) {
  const slider = box.querySelector('input');
  const show = () => box.style.setProperty('--at', `${slider.value}%`);
  const follow = (event) => {
    const area = box.getBoundingClientRect();
    slider.value = Math.min(100, Math.max(0, (event.clientX - area.left) / area.width * 100));
    show();
  };
  slider.addEventListener('input', show);
  box.addEventListener('pointerdown', (event) => {
    if (event.button !== 0) return;
    event.preventDefault();
    slider.focus({ focusVisible: false });
    box.setPointerCapture(event.pointerId);
    follow(event);
  });
  box.addEventListener('pointermove', (event) => {
    if (box.hasPointerCapture(event.pointerId)) follow(event);
  });
}
