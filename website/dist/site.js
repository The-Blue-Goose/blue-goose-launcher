const covers = [...document.querySelectorAll('.covers button')];
const scene = document.querySelector('#landscape');
const caption = document.querySelector('#current');
const count = document.querySelector('#count');
let current = 0;

function show(index) {
    current = (index + covers.length) % covers.length;
    covers.forEach((cover, i) => cover.setAttribute('aria-pressed', String(i === current)));
    const selected = covers[current];
    scene.src = selected.querySelector('.art').src;
    caption.textContent = selected.querySelector('.logo').alt;
    // Keep the result visible if the player scrolled past the scene on a phone.
    if (caption.getBoundingClientRect().bottom < 0) {
        scene.scrollIntoView({ block: 'start' });
    }
    count.textContent = [current + 1, covers.length].map((n) => String(n).padStart(2, '0')).join(' / ');
}

covers.forEach((button, i) => {
    button.addEventListener('click', () => show(i));
    button.addEventListener('keydown', (event) => {
        if (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight') return;
        event.preventDefault();
        show(i + (event.key === 'ArrowLeft' ? -1 : 1));
        covers[current].focus();
    });
});
document.querySelector('#previous').addEventListener('click', () => show(current - 1));
document.querySelector('#next').addEventListener('click', () => show(current + 1));
